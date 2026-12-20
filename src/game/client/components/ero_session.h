#ifndef GAME_CLIENT_COMPONENTS_ERO_SESSION_H
#define GAME_CLIENT_COMPONENTS_ERO_SESSION_H
#include "ero_storage.h"
#include "ero_review.h"

#include <base/io.h>
#include <base/net.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/client.h>
#include <engine/engine.h>
#include <engine/storage.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace EroSession
{
	struct CVisit
	{
		char m_Name[128]{};
		int64_t m_Ms = 0;
		int m_Finishes = 0, m_Visits = 1;
	};
	struct CRun
	{
		char m_Date[24]{};
		int m_Connections = 0, m_Returns = 0, m_Max = 0, m_Samples = 0;
		int64_t m_Sum = 0;
		std::vector<CVisit> m_Maps;
		std::vector<CVisit> m_Totals;
		std::map<std::string, size_t> m_Index;
		size_t m_Active = 0;
		int64_t m_Duration = 0, m_Wins = 0;
		int64_t Duration() const { return m_Duration; }
		void Add(const CVisit &V)
		{
			m_Maps.push_back(V);
			auto Result = m_Index.emplace(V.m_Name, m_Totals.size());
			m_Active = Result.first->second;
			if(Result.second)
				m_Totals.push_back(V);
			else
			{
				++m_Totals[m_Active].m_Visits;
				m_Totals[m_Active].m_Ms += V.m_Ms;
				m_Totals[m_Active].m_Finishes += V.m_Finishes;
			}
			m_Duration += V.m_Ms;
			m_Wins += V.m_Finishes;
		}
		void Finish()
		{
			m_Maps.back().m_Finishes++;
			m_Totals[m_Active].m_Finishes++;
			m_Wins++;
		}
	};
	inline CRun Current;
	using CRuns = std::vector<std::shared_ptr<const CRun>>;
	inline auto SavedRuns = std::make_shared<CRuns>();
	inline bool Recovered = false, Limited = false;
	inline bool Sounds = false, Online = false, Connected = false, Error = false;
	inline NETADDR Last{};
	inline int64_t LastTime = 0, NextPing = 0, NextSave = 0;
	inline constexpr const char *File = "ero_sessions_v1.dat";
	inline bool Dirty = false, Damaged = false;
	enum EOption { REVIEW, SUMMARY, QUICK_RETURN, RECOVERY, PREVIEW, NUM_OPTIONS };
	inline bool Enabled[NUM_OPTIONS] = {false, true, false, true, false};
	inline EroReview::CTracker Tracker;
	inline EroReview::CArchive Reviews;
	inline int64_t SummaryUntil = 0;
	inline bool Offer = false, Restored = false;
	inline char Server[NETADDR_MAXSTRSIZE]{}, LastMap[128]{}, Title[128]{};
	inline constexpr int Format = -202606;
	struct CCheckpoint
	{
		EroReview::CArchive m_Log;
		char m_aServer[NETADDR_MAXSTRSIZE]{}, m_aMap[128]{}, m_aTitle[128]{};
		int m_Online = 0, m_Options = 0;
		bool Valid() const
		{
			if(m_Online < 0 || m_Online > 1 || m_Options < 0 || m_Options >= (1 << NUM_OPTIONS) || m_Log.m_Count < 0 || m_Log.m_Count > 64)
				return false;
			NETADDR Addr{};
			if(m_aServer[sizeof(m_aServer) - 1] || (m_aServer[0] && (net_addr_from_str(&Addr, m_aServer) || !Addr.port)) ||
				m_aMap[127] || m_aTitle[127] || !str_utf8_check(m_aMap) || !str_utf8_check(m_aTitle))
				return false;
			for(int i = 0; i < m_Log.m_Count; ++i)
				if(!m_Log.m_aRuns[i].Valid() || !str_utf8_check(m_Log.m_aRuns[i].m_aMap))
					return false;
			return true;
		}
	};
	inline void Interrupt(bool Restart)
	{
		if(Tracker.Active())
		{
			Tracker.Interrupt(Reviews, Restart);
		}
	}
	inline void Finish(int Time)
	{
		if(!Online || Current.m_Maps.empty() || Time <= 0)
			return;
		if(Enabled[REVIEW])
		{
			if(!Tracker.Finish(Reviews, LastMap, Time))
				return;
			SummaryUntil = time_get() + 6 * time_freq();
		}
		Current.Finish();
		Dirty = true;
	}
	struct CSessionWrite final : public IJob
	{
		EroStorage::CWrite Output;
		std::shared_ptr<const CRuns> Past;
		CRun Live;
		CCheckpoint Snapshot{};
		bool Audio;
		bool Trimmed = false;
		explicit CSessionWrite(IStorage *Storage) : Output(Storage, File), Past(SavedRuns), Audio(Sounds)
		{
			// Only the active session is mutable. Do not copy its map index or totals.
			str_copy(Live.m_Date, Current.m_Date);
			Live.m_Connections = Current.m_Connections;
			Live.m_Returns = Current.m_Returns;
			Live.m_Max = Current.m_Max;
			Live.m_Samples = Current.m_Samples;
			Live.m_Sum = Current.m_Sum;
			Live.m_Maps = Current.m_Maps;
			Snapshot.m_Log = Reviews;
			if(Tracker.Active() && Enabled[RECOVERY])
				Snapshot.m_Log.Push(Tracker.m_Run);
			Snapshot.m_Online = Online;
			str_copy(Snapshot.m_aServer, Server);
			str_copy(Snapshot.m_aMap, LastMap);
			str_copy(Snapshot.m_aTitle, Title);
			for(int i = 0; i < NUM_OPTIONS; ++i)
				Snapshot.m_Options |= int(Enabled[i]) << i;
		}
		void Run() override
		{
			auto At = [&](int i) -> const CRun & {
				return Live.m_Maps.empty() ? *(*Past)[i] : i ? *(*Past)[i - 1] : Live;
			};
			int N = std::min(20, int(Past->size()) + int(!Live.m_Maps.empty()));
			size_t Size = 4 * sizeof(int) + sizeof(Snapshot);
			for(int i = 0; i < N; i++)
			{
				const auto &R = At(i);
				const size_t Bytes = 52 + 140 * R.m_Maps.size();
				if(Size + Bytes > 32 * 1024 * 1024)
				{
					N = i;
					Trimmed = true;
					break;
				}
				Size += Bytes;
			}
			Output.m_vBytes.reserve(Size);
			Output.Append(Format);
			Output.Append(N);
			Output.Append(Audio ? 1 : 0);
			for(int i = 0; i < N; ++i)
			{
				const auto &R = At(i);
				Output.Append(R.m_Date);
				Output.Append(R.m_Connections);
				Output.Append(R.m_Returns);
				Output.Append(R.m_Max);
				Output.Append(R.m_Samples);
				Output.Append(R.m_Sum);
				Output.Append(int(R.m_Maps.size()));
				for(const auto &V : R.m_Maps)
				{
					Output.Append(V.m_Name);
					Output.Append(V.m_Ms);
					Output.Append(V.m_Finishes);
				}
			}
			Output.Append(Snapshot);
			Output.Append(EroReview::Check(2166136261u, Output.m_vBytes.data(), Output.m_vBytes.size()));
			Output.Run();
		}
	};
	inline std::shared_ptr<CSessionWrite> Writer;
	inline void Save(IStorage *) { Dirty = true; }
	inline void Pump(IStorage *Storage, IEngine *Engine)
	{
		static int64_t RetryAt = 0;
		if(Writer)
		{
			if(!Writer->Done())
				return;
			Limited |= Writer->Trimmed;
			Error = !Writer->Output.m_Ok;
			Writer.reset();
			if(Error)
			{
				Dirty = true;
				RetryAt = time_get() + 45 * time_freq();
			}
		}
		if(!Dirty || Damaged || (Engine && RetryAt && time_get() < RetryAt))
			return;
		RetryAt = 0;
		if(Current.m_Maps.size() > 100000)
		{
			Error = Limited = true;
			RetryAt = time_get() + 45 * time_freq();
			return;
		}
		Dirty = false;
		Writer = std::make_shared<CSessionWrite>(Storage);
		if(Engine)
			Engine->AddJob(Writer);
		else
		{
			Writer->Run();
			Limited |= Writer->Trimmed;
			Error = !Writer->Output.m_Ok;
			Dirty = Error;
			Writer.reset();
		}
	}
	inline void Load(IStorage *Storage)
	{
		constexpr auto Temp = "ero_sessions_v1.dat.tmp";
		const bool Recover = !Storage->FileExists(File, IStorage::TYPE_SAVE);
		if(Recover && !Storage->FileExists(Temp, IStorage::TYPE_SAVE))
			return;
		auto F = Storage->OpenFile(Recover ? Temp : File, IOFLAG_READ, IStorage::TYPE_SAVE);
		if(!F)
		{
			Damaged = Error = true;
			return;
		}
		const auto Size = io_length(F);
		uint32_t Checksum = 2166136261u;
		auto Read = [&](auto &V) {
			if(io_read(F, &V, sizeof(V)) != sizeof(V))
				return false;
			Checksum = EroReview::Check(Checksum, &V, sizeof(V));
			return true;
		};
		CCheckpoint Snapshot{};
		bool Extended = false;
		auto Decode = [&]() {
			int N, Audio;
			if(!Read(N))
				return false;
			Extended = N == Format;
			if((Extended && !Read(N)) || N < 0 || N > 20 || !Read(Audio) || (Audio != 0 && Audio != 1))
				return false;
			Sounds = Audio == 1;
			for(int i = 0; i < N; i++)
			{
				CRun R;
				int Count;
				if(!Read(R.m_Date) || R.m_Date[23] || !str_utf8_check(R.m_Date) || !Read(R.m_Connections) || !Read(R.m_Returns) || !Read(R.m_Max) || !Read(R.m_Samples) || !Read(R.m_Sum) || !Read(Count) || Count < 1 || Count > 100000 || R.m_Connections < 0 || R.m_Returns < 0 || R.m_Returns > R.m_Connections || R.m_Max < 0 || R.m_Samples < 0 || R.m_Sum < 0 || R.m_Sum > int64_t(R.m_Max) * R.m_Samples)
					return false;
				for(int j = 0; j < Count; j++)
				{
					CVisit V;
					if(!Read(V.m_Name) || V.m_Name[127] || !str_utf8_check(V.m_Name) || !Read(V.m_Ms) || V.m_Ms < 0 || V.m_Ms > 31536000000LL || !Read(V.m_Finishes) || V.m_Finishes < 0 || V.m_Finishes > 20000)
						return false;
					R.Add(V);
				}
				SavedRuns->push_back(std::make_shared<const CRun>(std::move(R)));
			}
			if(Extended)
			{
				uint32_t Stored;
				if(!Read(Snapshot) || io_read(F, &Stored, sizeof(Stored)) != sizeof(Stored) || Stored != Checksum || !Snapshot.Valid() || (Snapshot.m_Online && !N))
					return false;
			}
			return true;
		};
		if(Size < 8 || Size > 32 * 1024 * 1024 || !Decode() || io_tell(F) != Size)
		{
			Sounds = false;
			Damaged = true;
			SavedRuns->clear();
			Error = true;
		}
		io_close(F);
		if(Damaged)
		{
			// Never replace earlier diagnostic copies or promote unvalidated data.
			for(int Slot = 0; Slot < 8; ++Slot)
			{
				char Archive[96];
				str_format(Archive, sizeof(Archive), "ero_sessions_v1.dat.bad-%d", Slot);
				if(Storage->FileExists(Archive, IStorage::TYPE_SAVE))
					continue;
				if(!Storage->RenameFile(Recover ? Temp : File, Archive, IStorage::TYPE_SAVE))
					return;
				Recovered = true;
				Damaged = Error = false;
				if(!Recover && Storage->FileExists(Temp, IStorage::TYPE_SAVE))
					Load(Storage);
				return;
			}
		}
		if(Recover && !Damaged && !EroStorage::Replace(Storage, Temp, File))
			Damaged = Error = true;
		if(Extended && !Damaged)
		{
			Reviews = Snapshot.m_Log;
			for(int i = 0; i < NUM_OPTIONS; ++i)
				Enabled[i] = Snapshot.m_Options & (1 << i);
			str_copy(Server, Snapshot.m_aServer);
			str_copy(LastMap, Snapshot.m_aMap);
			str_copy(Title, Snapshot.m_aTitle);
			Offer = Enabled[QUICK_RETURN] && Snapshot.m_Online && Server[0];
			if(Snapshot.m_Online && Enabled[RECOVERY])
			{
				// Transfer the last absolute checkpoint, never add it to itself.
				Current = *SavedRuns->front();
				SavedRuns->erase(SavedRuns->begin());
				net_addr_from_str(&Last, Server);
				Restored = true;
			}
			Dirty = Snapshot.m_Online;
		}
	}
	inline int64_t Now() { return int64_t(time_get() * (1000.0 / time_freq())); }
	inline void Advance(int64_t T)
	{
		if(Online && T > LastTime)
		{
			Current.m_Maps.back().m_Ms += T - LastTime;
			Current.m_Duration += T - LastTime;
			Current.m_Totals[Current.m_Active].m_Ms += T - LastTime;
			LastTime = T;
		}
	}
	// Split before accepting another visit. A pending writer keeps its own
	// immutable list, so rotating never copies historical maps or indexes.
	inline void RotateIfFull()
	{
		if(Current.m_Maps.size() < 100000)
			return;
		auto Next = std::make_shared<CRuns>(*SavedRuns);
		Next->insert(Next->begin(), std::make_shared<const CRun>(std::move(Current)));
		if(Next->size() > 19)
			Next->resize(19);
		SavedRuns = std::move(Next);
		Current = CRun{};
		Limited = Dirty = true;
	}
	inline void State(IStorage *Storage, int New, const NETADDR &Address, const char *Map)
	{
		auto T = Now();
		if(Online)
		{
			Advance(T);
			Interrupt(false);
			Tracker = {};
			SummaryUntil = 0;
			Online = false;
			Save(Storage);
		}
		if(New != IClient::STATE_LOADING && New != IClient::STATE_ONLINE)
			Connected = false;
		if(New != IClient::STATE_ONLINE)
			return;
		RotateIfFull();
		if(Current.m_Maps.empty())
			str_timestamp_format(Current.m_Date, sizeof(Current.m_Date), "%d.%m.%Y %H:%M");
		if(!Connected)
		{
			if(Current.m_Connections && net_addr_comp(&Last, &Address) == 0)
				Current.m_Returns++;
			Current.m_Connections++;
			Last = Address;
		}
		Connected = Online = true;
		Offer = false;
		net_addr_str(&Address, Server, sizeof(Server), true);
		str_copy(LastMap, Map);
		Title[0] = 0;
		Dirty = true;
		LastTime = NextPing = T;
		NextSave = T + (Enabled[RECOVERY] ? 15000 : 60000);
		CVisit V;
		str_copy(V.m_Name, Map);
		Current.Add(V);
	}
	inline void Update(IStorage *Storage, int Ping)
	{
		if(!Online)
			return;
		auto T = Now();
		if(T < NextPing)
			return;
		Advance(T);
		NextPing = T + 1000;
		if(Ping >= 0)
		{
			Current.m_Samples++;
			Current.m_Sum += Ping;
			Current.m_Max = std::max(Current.m_Max, Ping);
		}
		if(T >= NextSave)
		{
			Save(Storage);
			NextSave = T + (Enabled[RECOVERY] ? 15000 : 60000);
		}
	}
}
#endif
