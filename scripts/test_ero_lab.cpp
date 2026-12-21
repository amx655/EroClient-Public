#include <game/client/components/ero_lab.h>
#include <game/client/components/ero_optimizer.h>
#include <cassert>
int main()
{
	const EroLab::TGraphics Original{75, 1, 2, 70};
	for(int i = 0; i < 4; ++i)
	{
		EroLab::COptimizerBackup Saved{i, Original};
		auto Current = EroLab::PROFILES[i];
		assert(Saved.Valid() && Saved.Restore(Current) == Original);
		Current[0] = 91;
		assert(Saved.Restore(Current)[0] == 91);
		Saved.m_Before[3] = 101;
		assert(!Saved.Valid() && Saved.Restore(Current) == Current);
	}
	assert(!EroLab::Backup.Valid());
	EroLab::CBlackBox Box;
	Box.Notify(0, "one");
	const char aDuplicate[] = "one";
	Box.Notify(10, aDuplicate);
	assert(Box.m_NumNotices == 1 && Box.m_Until == 4000);
	for(const auto *pKey : {"two", "three", "four", "five"})
		Box.Notify(20, pKey);
	assert(Box.m_NumNotices == 4 && !std::strcmp(Box.m_apNotices[0], "one"));
	Box.AdvanceNotice(4000);
	assert(Box.m_NumNotices == 3 && !std::strcmp(Box.m_apNotices[0], "three"));
	Box.AdvanceNotice(8000);
	Box.AdvanceNotice(12000);
	Box.AdvanceNotice(16000);
	assert(!Box.m_NumNotices && !Box.m_Until);
	Box.Reset();
	Box.Push(1000, 5, 20, 25);
	assert(!Box.Recent(1000, 5));
	Box.Push(1100, 5, 70, 25);
	assert(Box.Recent(1100, 5) == 2);
	Box.Push(1150, 32, 70, 25);
	assert(Box.Recent(1150, 5) == 3);
	assert(!Box.Recent(6200, 5));
	for(int i = 0; i < 610; ++i)
		Box.Push(1200 + i * 100, 4, 70, 25);
	assert(!Box.Recent(62200, 60));
	Box.Push(62300, 45, 70, 25);
	assert(Box.Recent(62300, 5) == 1);
	Box.Reset();
	assert(!Box.Recent(62300, 5));
	Box.m_Enabled = true;
	Box.Transition(100, Box.CONNECT);
	Box.Transition(300, Box.LOAD);
	Box.Push(500, 300, 90, 25);
	assert(!Box.Recent(500, 5) && Box.Event(500, 1)->m_Flags == Box.LOAD);
	for(int i = 1; i <= 20; ++i)
		Box.Push(500 + i * 100, 8, 24, 25);
	Box.Push(2600, 8, 90, 25);
	assert(Box.Recent(2600, 5) == Box.NETWORK);
	assert(Box.Event(2600, Box.m_Seq)->m_Base == 24);
	Box.Push(2700, 38, 91, 25);
	assert(Box.Event(2700, Box.m_Seq)->m_Flags == 3);
	Box.Transition(2800, Box.FOCUS);
	Box.Push(9000, 6000, 24, 25);
	assert(!Box.Recent(9000, 5));
	assert(Box.Event(9000, Box.m_Seq)->m_Flags == Box.FOCUS);
	// Context records remain browsable but never replace gameplay evidence.
	assert(Box.Preferred(15000) == 23);
	assert(Box.Explain(15000)[0] == 'F');
	assert(Box.Event(69000, Box.m_Seq));
	assert(!Box.Event(129000, Box.m_Seq));
	Box.Push(70000, 50, -1, 25);
	assert(Box.Event(70000, Box.m_Seq)->m_Flags == Box.UNKNOWN);
	assert(Box.Recent(99000, 30) == Box.FRAME);
	assert(!Box.Recent(100000, 30));

	Box.Reset();
	for(int i = 0; i < 100; ++i)
		Box.Push(i * 5, 5, -1, 25);
	Box.Push(520, 17, -1, 25); // short hitch under the absolute threshold
	Box.Push(525, 5, -1, 25);
	const auto Freeze = Box.m_Gameplay;
	assert(Box.Event(525, Freeze)->m_Peak == 17);
	Box.Transition(600, Box.FOCUS);
	Box.Push(900, 300, -1, 25);
	Box.Transition(1100, Box.LOAD);
	Box.Push(1400, 300, -1, 25);
	for(int i = 15; i < 1200; ++i)
		Box.Push(i * 100, 5, -1, 25);
	assert(Box.Preferred(119900) == Freeze && Box.Event(119900, Freeze));
	assert(!Box.Event(120525, Freeze));

	Box.Reset();
	for(int i = 0; i < 100; ++i)
		Box.Push(i * 33, 33, -1, 25, i % 45);
	assert(Box.m_Gameplay < 0); // fixed 30 FPS cap
	Box.Push(5000, 1700, -1, 25, 1700);
	assert(Box.Event(5000, Box.m_Gameplay)->m_Flags == Box.UNKNOWN);
	Box.Reset();
	for(int i = 0; i < 60; ++i)
		Box.Push(i * 5, 5, -1, 25);
	for(int i = 0; i < 4; ++i)
		Box.Push(310 + i * 9, 9, -1, 25);
	assert(Box.Event(340, Box.m_Gameplay)->m_Drop);

	Box.Reset();
	assert(Box.FreshPing(10, 23, 0) < 0);
	assert(Box.FreshPing(10, 24, 0) < 0);
	assert(Box.FreshPing(11, 23, 0) < 0);
	Box.Push(100, 5, Box.FreshPing(12, 24, 0), 25);
	assert(Box.HasPing(100) && !Box.HasPing(2600));
	assert(Box.FreshPing(13, 24, 0) < 0);
	assert(Box.FreshPing(14, 150, 1) < 0);
	for(int i = 0; i < 8; ++i)
		Box.Push(3000 + i * 1000, 5, 22 + i % 2, 25);
	assert(Box.m_Gameplay < 0);
	Box.Push(11000, 5, 39, 25);
	assert(Box.Event(11000, Box.m_Seq)->m_Flags == Box.NETWORK);
	Box.Push(12000, 5, 21, 25);
	Box.Push(13000, 5, 38, 25);
	assert(Box.Event(13000, Box.m_Seq)->m_Jitter > 6);
	Box.Push(13005, 100, -1, 25);
	assert(Box.Event(13005, Box.m_Seq)->m_Flags == 3);

	// There is no confirmed packet loss counter. A receive gap is only a
	// delay, never a loss estimate, and is recorded once per interruption.
	Box.Reset();
	Box.Push(100, 5, -1, 25, -1);
	assert(Box.m_Gameplay < 0);
	Box.Push(400, 5, -1, 25, 300);
	const auto Gap = Box.m_Gameplay;
	assert(Box.Event(400, Gap)->m_ReceiveAge == 300);
	assert(Box.Event(400, Gap)->m_Ping < 0);
	Box.Push(600, 5, -1, 25, 500);
	assert(Box.m_Gameplay == Gap);
	float aMs[1000];
	std::fill_n(aMs, 1000, 5.f);
	aMs[0] = 50;
	EroLab::CResult R;
	R.Measure(aMs, 1000, 25);
	assert(R.m_Spikes == 1 && R.m_P99 == 5 && R.m_Tail == 20 && std::abs(R.m_Low - 10000. / 95) < .001);
	auto &B = EroLab::Bench;
	B.Start(1024, 768, 25);
	for(int64_t i = 1; i < 3100; ++i)
		B.Frame(i * 10000000);
	assert(!B.m_Active && B.m_Done == 3 && B.m_aResults[2].m_Fps == 100);
	auto &P = EroLab::Profile;
	P.Set(true);
	P.m_Count = 2;
	for(int i = 0; i < 10; ++i)
	{
		P.m_Live.m_Rows[1].m_Update.Add(500);
		P.Frame(P.m_Since + 1000000000);
	}
	assert(P.m_Size == 8 && P.Get(7).m_Order[0] == 1);
}
