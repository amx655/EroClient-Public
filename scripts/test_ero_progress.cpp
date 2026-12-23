#include <game/client/components/ero_progress.h>
#include <cassert>

int main()
{
	CEroProgress P;
	P.Observe(1, 0, 100, 50, 0, 0, -1, false);
	assert(P.m_Value == -1);
	P.m_Mask = 1 | 8 | 16;
	P.Observe(1, 0, 101, 50, 50, 0, 0, true);
	assert(P.m_Value == 25);
	P.Observe(1, 0, 102, 50, 50, 50, 3, true);
	assert(P.m_Value == 50);
	P.Finish(2, 103);
	assert(P.m_Value == 50);
	P.Finish(1, 104);
	assert(P.m_Value == 100 && P.m_Length == 0); // joined mid-run
	P.Interrupt();
	for(int i = 0; i < 10; ++i)
		P.Observe(1, 200, 200 + i * 10, 50, i < 5 ? i * 100 : (9 - i) * 100, 0, i == 5 ? 3 : -1, true);
	P.Finish(1, 300);
	assert(P.m_Length == 10);
	P.Observe(1, 400, 410, 50, 100, 0, -1, true);
	assert(P.m_Value == 10);
	P.Observe(1, 400, 420, 50, 100, 0, 3, true);
	assert(P.m_Value == 80);
	for(auto &Point : P.m_Reference)
		Point.m_Checkpoint = -1;
	P.Observe(1, 500, 510, 50, 100, 0, -1, true);
	assert(P.m_Value == -1); // indistinguishable crossing
	P.Interrupt();
	assert(P.m_Value == -1 && P.m_Size == 0);
}
