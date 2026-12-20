#include <game/client/components/ero_review.h>
#include <cassert>

int main()
{
	using namespace EroReview;
	CTracker T;
	CArchive Log;
	auto Sample = [&](int Tick, int Start, bool Frozen = false, bool Known = true) {
		T.Sample(Log, "A", 1, Tick, 50, Start, Known, Frozen);
	};
	Sample(100, 100);
	Sample(105, 100, true);
	Sample(115, 100);
	assert(T.m_Run.m_Freezes == 1 && T.m_Run.m_FrozenMs == 200);
	CArchive Snapshot = Log;
	Snapshot.Push(T.m_Run);
	assert(Snapshot.m_Count == 1 && !Snapshot.m_aRuns[0].m_Finish && !Log.m_Count);
	auto Hash = Check(1, &Snapshot, sizeof(Snapshot));
	Snapshot.m_Count = 0;
	assert(Hash != Check(1, &Snapshot, sizeof(Snapshot)));
	T.Interrupt(Log, true);
	Sample(116, 100);
	Sample(125, 125);
	Sample(145, -1);
	assert(T.Finish(Log, "A", 400) && !T.Finish(Log, "A", 400));
	assert(Log.m_Count == 2 && Log.Best("A") == 400 && !Log.Best("B"));
	assert(Log.m_aRuns[0].m_Restarts == 1 && !Log.m_aRuns[1].m_Finish);
	Sample(150, 150, false, false);
	assert(T.m_Run.m_Freezes == -1 && !T.m_Run.m_Restarts);
	for(int i = 0; i < 70; ++i)
		Log.Push(T.m_Run);
	assert(Log.m_Count == 64 && !Log.Best("A"));
	assert(MapVote("Map: A [★★]", "").m_Stars == 2);
	assert(MapVote("Change map: A", "").m_Name == "A");
	assert(MapVote("B", "/map").m_Stars == -1);
	assert(MapVote("Kick player", "").m_Name.empty());
}
