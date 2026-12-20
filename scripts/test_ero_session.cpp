#include <game/client/components/ero_session.h>

#include <cassert>

int main()
{
	using namespace EroSession;
	CVisit Visit{};
	Visit.m_Ms = 5;
	for(int i = 0; i < 99999; ++i)
		Current.Add(Visit);
	RotateIfFull();
	assert(!Dirty && SavedRuns->empty());
	Current.Add(Visit);
	SavedRuns->resize(20, std::make_shared<const CRun>());
	const auto Pending = SavedRuns;
	RotateIfFull();
	assert(Pending->size() == 20 && Pending->front()->m_Maps.empty());
	assert(Limited && Dirty && SavedRuns->size() == 19);
	assert(SavedRuns->front()->Duration() == 500000);
	Current.Add(Visit);
	assert(Current.Duration() == 5 && SavedRuns->front()->m_Maps.size() == 100000);
}
