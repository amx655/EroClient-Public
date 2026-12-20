#include <engine/shared/ero_network.h>

#include <cassert>
#include <cstdio>

using namespace EroNetwork;

int main()
{
	CMonitor M;
	CSettings S{1, 1, 20, 1, 2};
	assert(S.Valid() && !CSettings{}.Valid());
	for(auto &Slot : g_aRegions)
	{
		assert(!Slot.Valid());
		Slot = S;
		assert(Slot == S);
	}
	auto Bad = S;
	Bad.m_Manual = 301;
	assert(!Bad.Valid());
	Bad = S;
	Bad.m_Profile = 3;
	assert(!Bad.Valid());
	assert(!CResult{}.Valid());
	M.Observe(0, 1, 30, 0, 10, S);
	M.Observe(200, 1, 80, 0, 10, S);
	assert(M.m_Jitter == -1);
	M.Observe(400, 2, 40, 0, 10, S);
	assert(M.m_Jitter == 10);
	M.Observe(3000, 3, 40, 0, 10, S);
	assert(M.m_Jitter == -1);
	M.Reset();
	M.m_RttTime = 10;
	M.m_Rtt = 99;
	M.Start(1000, S);
	for(int I = 0; I <= 150; ++I)
		M.Observe(1000 + I * 200, I, 42, 15, 20, S);
	assert(M.m_Status == CMonitor::SAVED);
	const auto &A = g_aResults[1];
	assert(A.Valid() && A.m_Rtt == -1 && A.m_Jitter == -1 && A.m_Count == 151 && A.m_Age == 15 && A.m_Margin == 20);
	S.m_Profile = 2;
	M.Start(32000, S);
	for(int I = 0; I <= 150; ++I)
	{
		if(I == 20)
		{
			M.m_RttTime = 36000;
			M.m_Rtt = 67;
		}
		M.Observe(32000 + I * 200, 200 + I, 42 + I % 2 * 8, I == 40 ? 160 : 10, 18, S);
	}
	const auto &R = g_aResults[2];
	assert(R.Valid() && R.m_Rtt == 67 && R.m_Jitter == 8 && R.m_Peak == 160 && R.m_Age == 11 && R.m_Margin == 18);
	assert(A.m_Age == 15 && !g_aResults[0].Valid());
	assert(M.m_Next == 2);
	M.Start(63000, S);
	M.Observe(63000, 400, 50, 10, 18, S);
	S.m_Auto = 0;
	M.Observe(63001, 400, 50, 10, 18, S);
	assert(M.m_Status == CMonitor::INTERRUPTED && R.m_Rtt == 67);
	M.Start(63200, S);
	M.Reset();
	assert(M.m_Status == CMonitor::INTERRUPTED && M.m_RttTime < 0 && M.m_Last < 0 && R.m_Rtt == 67);
	M.Start(0, S);
	for(int I = 0; I <= 150; ++I)
		M.Observe(I * 200, I, -1, -1, 10, S);
	assert(M.m_Status == CMonitor::INTERRUPTED && R.m_Rtt == 67);
	std::puts("PASS network samples, freshness, history wrap, comparison, interruption, region validation");
}
