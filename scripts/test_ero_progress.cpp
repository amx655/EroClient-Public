#include <game/client/components/ero_progress.h>
#include <cassert>

int main()
{
	CEroProgress P;
	P.Observe(1, 100, 100);
	assert(P.m_Value == 0);
	P.Observe(1, 100, 160);
	P.Finish(2, 160);
	assert(P.m_Value == -1);
	P.Finish(1, 170);
	assert(P.m_Value == 100);
	P.Observe(1, 180, 181);
	assert(P.m_Value == -1);
	P.Interrupt();
	P.Finish(1, 200);
	assert(P.m_Value == -1);
}
