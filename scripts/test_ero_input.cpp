#include <game/client/components/ero_input.h>

#include <cassert>
#include <cmath>
#include <cstdio>

using namespace EroInput;

int main()
{
	static_assert(Action("+hook") == HOOK && Action("+fire") == ATTACK);
	static_assert(Action("+jump") == JUMP && Action("+left") == LEFT && Action("+right") == RIGHT);
	static_assert(Action("+fire; +hook") == COUNT && Action("+weapon1") == COUNT && Action("+nextweapon") == COUNT);
	CState Main, Dummy;
	assert(!g_Options.m_Debounce && !g_Options.m_Subtick && !g_Options.m_Snap);
	for(auto Id : {HOOK, ATTACK, JUMP, LEFT, RIGHT})
	{
		assert(Main.Accept(Id, 1, false, 5, 0, 1, 2));
		assert(!Main.Accept(Id, 1, true, 5, 1000000, 3, 4));
		assert(Main.Accept(Id, 1, false, 5, 1000000, 5, 6)); // Released and pressed again.
		assert(Main.Accept(Id, 1, true, 0, 1000000, 0, 0));
		assert(Main.Accept(Id, 1, true, 5, 6000000, 0, 0));
		assert(Main.Accept(Id, 2, true, 5, 1000000, 0, 0));
	}
	assert(Main.m_Accepted == 10 && Main.m_Filtered == 5 && Main.m_X == 5);
	assert(Dummy.Accept(HOOK, 1, false, 5, 1000000, 1, 2));
	assert(Dummy.m_X == 1 && Main.m_X == 5);
	auto Press = [&](EAction Id, int Ms) {
		return Main.Accept(Id, 1, false, 5, int64_t(Ms) * 1000000, float(Ms), -1.f);
	};
	g_Options.Set(99, -1, 5);
	assert(!g_Options.m_Snap && !g_Options.m_Delay && !g_Options.m_Subtick);
	g_Options.Set(LAST_INPUT, 250, 1);
	assert(g_Options.m_Delay == 200);
	g_Options.Set(LAST_INPUT, 10, 1);
	assert(Press(LEFT, 1) && Press(RIGHT, 2));
	assert(Main.Direction(true, true, g_Options, 11999999) == 0);
	assert(Main.Direction(true, true, g_Options, 12000000) == 1);
	assert(Main.Direction(true, false, g_Options, 12000000) == -1);
	assert(Main.Direction(false, false, g_Options, 12000000) == 0);
	assert(Press(LEFT, 20));
	assert(Main.Direction(true, true, g_Options, 30000000) == -1);
	g_Options.Set(NEUTRAL, 0, 1);
	assert(Main.Direction(true, true, g_Options, 30000000) == 0);
	assert(Press(HOOK, 31) && Main.HasAim(true) && !Main.HasAim(false));
	assert(Press(ATTACK, 32) && Main.HasAim(false));
	assert(Main.m_AimPending && Main.m_X == 32 && !Dummy.m_AimPending);
	Main.ClearPending();
	assert(!Main.m_AimPending && !Main.m_LastDirection);
	assert(Main.m_Presses[HOOK].m_Key == -1 && Dummy.m_Presses[HOOK].m_Key == 1);
	g_Options.Set(LAST_INPUT, 10, 1, 1, 151);
	assert(g_Options.m_Debounce && g_Options.m_CustomMs == 150 && g_Options.m_Subtick && g_Options.m_Snap == LAST_INPUT);
	assert(OffsetMs(CLASSIC, true, 37, 0, 0) == 37);
	assert(OffsetMs(FAST, true, 37, 0, 0) == 20 && OffsetMs(SMOOTH, true, 37, 0, 0) == 5);
	assert(OffsetMs(ADAPTIVE, true, 0, 44, 0) == 12 && OffsetMs(ADAPTIVE, true, 0, 120, 0) == 20);
	assert(OffsetMs(CUSTOM, false, 20, 0, 150) == 0);
	CAdaptive Adaptive;
	assert(Adaptive.Update(100, 20, -1, -1) == 20);
	assert(Adaptive.Update(104, 12, 250, 40) == 20);
	assert(Adaptive.Update(105, 20, 150, -1) == 19);
	assert(Adaptive.Update(110, 20, 10, 25) == 18);
	assert(Adaptive.Update(115, 20, 10, -1) == 19);
	assert(Adaptive.Update(1, 12, 200, 25) == 8);
	CTester Tester;
	Tester.Observe(LEFT, 1, true, false, 0);
	Tester.Observe(RIGHT, 2, true, false, 1000000);
	Tester.Observe(LEFT, 1, true, false, 2000000);
	assert(Tester.m_State.m_Accepted == 2 && Tester.m_State.m_LastDirection == 1);
	assert(Tester.m_State.Direction(true, true, g_Options, 11000000) == 1);
	Tester.Observe(RIGHT, 2, false, true, 12000000);
	assert(Tester.m_State.Direction(Tester.m_Keys[LEFT], Tester.m_Keys[RIGHT], g_Options, 12000000) == -1);
	Tester.Observe(ATTACK, 3, true, true, 13000000);
	assert(!Tester.m_Keys[ATTACK] && !Tester.m_Down && Tester.m_Last == ATTACK);
	assert(!g_aState[0].m_AimPending && !g_aState[1].m_AimPending);
	int aTicks[200]{};
	for(int Tick = 199; Tick <= 208; ++Tick)
		aTicks[Tick % 200] = Tick;
	for(int Ms : {0, 1, 5, 8, 10, 15, 20, 40, 150})
	{
		COffset Offset{OffsetMs(CUSTOM, true, 0, 0, Ms)};
		assert(Offset.Ticks() == (Ms + 19) / 20);
		for(int I = 0; I <= 1000; ++I)
		{
			int Tick = 200;
			float Intra = I / 1000.f;
			Offset.Apply(Tick, Intra);
			assert(Intra >= 0 && Intra <= 1 && ExactPair(aTicks, Tick, 199, 200 + Offset.Ticks()));
			assert(std::abs(((Tick - 200) + double(Intra)) * 20 - I / 50.0 - Ms) < 0.00001);
		}
		std::printf("%d ms: %d extra ticks, 1001 phases OK\n", Ms, Offset.Ticks());
	}
	assert(!ExactPair(aTicks, 0, 0, 208) && !ExactPair(aTicks, 200, 200, 208));
	aTicks[0] = 0;
	assert(!ExactPair(aTicks, 200, 0, 208));
	aTicks[0] = 200;
	aTicks[199] = 399;
	assert(!ExactPair(aTicks, 200, 0, 208));
}
