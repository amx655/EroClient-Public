#include <game/client/components/ero_review.h>
#include <cassert>

int main()
{
	using namespace EroReview;
	CArchive Log;
	CAttempt A{};
	A.m_aMap[0] = 'A';
	A.m_Finish = 400;
	Log.Push(A);
	assert(Log.Best("A") == 400 && !Log.Best("B"));
	auto Hash = Check(1, &Log, sizeof(Log));
	for(int i = 0; i < 70; ++i)
		Log.Push(CAttempt{});
	assert(Log.m_Count == 64 && !Log.Best("A"));
	assert(Hash != Check(1, &Log, sizeof(Log)));
	assert(MapVote("Map: A [★★]", "").m_Stars == 2);
	assert(MapVote("Change map: A", "").m_Name == "A");
	assert(MapVote("B", "/map").m_Stars == -1);
	assert(MapVote("Kick player", "").m_Name.empty());
}
