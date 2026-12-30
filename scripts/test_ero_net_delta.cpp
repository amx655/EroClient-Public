#include <engine/shared/snapshot.h>
#include <engine/shared/compression.h>

#ifdef ERO_TEST_LOOPBACK
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>

#ifdef NDEBUG
#error Run this test with assertions enabled
#endif

static void CheckReinsert(CSnapshotDelta &Delta)
{
	CSnapshotBuffer Base, Out;
	CSnapshotBuilder Builder;
	Builder.Init();
	for(int i = 0; i < CSnapshot::MAX_ITEMS; ++i)
		assert(Builder.NewItem(1, i, &i, sizeof(i)));
	const int Size = Builder.Finish(&Base);
	// Delete a base item, update it twice and check that the last diff
	// still uses the original value. Fill every slot in the lookup.
	std::vector<int> Data{1, 17, 0, 65539};
	for(int i = 0; i < 17; ++i)
		Data.insert(Data.end(), {1, 3, 1, i});
	assert(Delta.UnpackDelta(Base.AsSnapshot(), &Out, Data.data(), Data.size() * sizeof(int)) == Size);
	assert(Out.AsSnapshot()->GetItem(CSnapshot::MAX_ITEMS - 1)->Data()[0] == 19);
	Data = {CSnapshot::MAX_ITEMS, CSnapshot::MAX_ITEMS, 0};
	for(int i = 0; i < CSnapshot::MAX_ITEMS; ++i)
		Data.push_back(65536 + i);
	for(int i = 0; i < CSnapshot::MAX_ITEMS; ++i)
		Data.insert(Data.end(), {2, i, 1, i});
	assert(Delta.UnpackDelta(Base.AsSnapshot(), &Out, Data.data(), Data.size() * sizeof(int)) == Size);
	for(int i = 0; i < CSnapshot::MAX_ITEMS; ++i)
		assert(Out.AsSnapshot()->GetItem(i)->Key() == 131072 + i);
	++Data[1];
	Data.insert(Data.end(), {3, 0, 1, 0});
	assert(Delta.UnpackDelta(Base.AsSnapshot(), &Out, Data.data(), Data.size() * sizeof(int)) == -302);
}

int main()
{
	static CSnapshotDelta Delta;
	CSnapshotBuffer Base, Out;
	CheckReinsert(Delta);
#ifdef ERO_TEST_LOOPBACK
	const int Socket = socket(AF_INET, SOCK_DGRAM, 0);
	sockaddr_in Addr{};
	Addr.sin_family = AF_INET;
	Addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	socklen_t Length = sizeof(Addr);
	assert(bind(Socket, (sockaddr *)&Addr, Length) == 0);
	assert(getsockname(Socket, (sockaddr *)&Addr, &Length) == 0);
	for(int Count : {128})
#else
	for(int Count : {16, 128, 512})
#endif
	{
		CSnapshotBuilder Builder;
		Builder.Init();
		for(int i = 0; i < Count; ++i)
			assert(Builder.NewItem(1, i, &i, sizeof(i)));
		const int Size = Builder.Finish(&Base);
		std::vector<int> Data{0, Count, 0};
		for(int i = Count - 1; i >= 0; --i)
			Data.insert(Data.end(), {1, i, 1, 1});
#ifdef ERO_TEST_LOOPBACK
		unsigned char aWire[900], aReceived[900];
		const int Bytes = CVariableInt::Compress(Data.data(), Data.size() * sizeof(int), aWire, sizeof(aWire));
		assert(Bytes > 0);
#endif
		// Deterministic delivery schedule, independent deltas against one
		// acknowledged base. Loss is injected before sending.
		for(int Mode = 0; Mode < 3; ++Mode)
		{
			std::vector<double> Times;
			int Received = 0;
			for(int Frame = 0; Frame < 600; ++Frame)
			{
				const int Burst = Mode && Frame % 5 == 4 ? 5 : Mode ? 0 : 1;
				if(!Burst)
					continue;
				const int Delivered = Burst - (Mode == 2 && Frame % 10 == 4);
#ifdef ERO_TEST_LOOPBACK
				for(int i = 0; i < Delivered; ++i)
					assert(sendto(Socket, aWire, Bytes, 0, (sockaddr *)&Addr, Length) == Bytes);
#endif
				const auto Start = std::chrono::steady_clock::now();
				for(int i = 0; i < Delivered; ++i)
				{
#ifdef ERO_TEST_LOOPBACK
					assert(recv(Socket, aReceived, sizeof(aReceived), MSG_DONTWAIT) == Bytes);
					assert(CVariableInt::Decompress(aReceived, Bytes, Data.data(), Data.size() * sizeof(int)) == (long)(Data.size() * sizeof(int)));
#endif
					const int Result = Delta.UnpackDelta(Base.AsSnapshot(), &Out, Data.data(), Data.size() * sizeof(int));
					assert(Result == Size);
					++Received;
				}
				Times.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - Start).count());
			}
			assert(Received == (Mode == 2 ? 540 : 600));
			for(int i = 0; i < Count; ++i)
				assert(Out.AsSnapshot()->GetItem(i)->Data()[0] == i + 1);
			std::sort(Times.begin(), Times.end());
			printf("%d mode=%d decoded=%d median_us=%.2f p95_us=%.2f\n", Count, Mode, Received, Times[Times.size() / 2], Times[Times.size() * 95 / 100]);
		}
	}
#ifdef ERO_TEST_LOOPBACK
	close(Socket);
#endif
}
