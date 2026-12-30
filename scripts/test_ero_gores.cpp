#include <game/client/components/ero_gores.h>

#include <game/gamecore.h>
#include <cassert>

using namespace std::chrono_literals;

int main()
{
	static_assert(CEroGoresWheel::CycleBind("+nextweapon"));
	static_assert(CEroGoresWheel::CycleBind("+prevweapon"));
	static_assert(!CEroGoresWheel::CycleBind("+weapon1"));
	static_assert(!CEroGoresWheel::CycleBind("+weapon2"));
	static_assert(!CEroGoresWheel::CycleBind("+weapon3"));
	static_assert(!CEroGoresWheel::CycleBind("+fire"));
	static_assert(!CEroGoresWheel::CycleBind("+nextweapon; +hook"));
	CEroGoresWheel Main, Dummy;
	assert(Main.Select(0ms, 0, 1) == 2);
	assert(Main.Select(0ms, 2, 1) == 0);
	assert(Main.Select(75ms, 2, 2) == 0);
	assert(Main.Select(140ms, 2, 2) == 0);
	assert(Main.Select(229ms, 2, 2) == 0);
	assert(Dummy.Select(230ms, 0, 2) == 1);
	assert(Main.Select(319ms, 2, 1) == 1);
	assert(Main.Select(409ms, 1, 2) == 2);
	assert(Main.Select(500ms, 3, 3) == 1);

	for(int Mode : {1, 2})
	{
		EroGores::CClick Gesture;
		int Slot = 2, Counter = 0;
		assert(Gesture.HandlePress(0ms, Mode, 2, Slot) && Slot == 1);
		Gesture.Update(1ms, 1, 0, Slot, Counter, INPUT_STATE_MASK);
		assert(Counter == 2);
		assert(Gesture.HandlePress(100ms, Mode, 1, Slot));
		if(Mode == 2)
		{
			assert(Slot == 1);
			assert(Gesture.HandlePress(200ms, Mode, 1, Slot));
		}
		assert(Slot == 2);
		Gesture.Update(210ms, 2, 1, Slot, Counter, INPUT_STATE_MASK);
		assert(Counter == 2);
		assert(Gesture.HandlePress(250ms, Mode, 1, Slot));
		assert(!Gesture.HandlePress(300ms, Mode, 2, Slot));
		assert(!Gesture.HandlePress(400ms, Mode, 2, Slot));
		Gesture.SelectWeapon();
		Slot = 1;
		assert(Gesture.HandlePress(410ms, Mode, 1, Slot) && Slot == 1);
		assert(Gesture.HandlePress(800ms, Mode, 1, Slot) && Slot == 1);
	}
	EroGores::CClick Disabled;
	int Slot = 2;
	assert(Disabled.HandlePress(0ms, 0, 2, Slot) && Disabled.HandlePress(100ms, 0, 2, Slot) && Slot == 1);
	assert(!EroGores::ClickEnabled);
	EroGores::CClick Click;
	int Wanted = 0;
	int Fire = 0;
	auto Update = [&](std::chrono::milliseconds Now, int Slot, int Attack) {
		Click.Update(Now, Slot, Attack, Wanted, Fire, INPUT_STATE_MASK);
	};
	Update(0ms, 1, 20);
	assert(Wanted == 0 && Fire == 0); // Enabling the mode is not a weapon bind.
	Click.Press(1ms, Wanted);
	Update(2ms, 2, 20);
	assert(Wanted == 1 && Fire == 0);
	Click.Press(30ms, Wanted);
	Update(50ms, 1, 20);
	assert(CountInput(0, Fire).m_Presses == 1 && CountInput(0, Fire).m_Releases == 1);
	for(int i = 51; i < 140; i++)
		Update(std::chrono::milliseconds(i), 1, 20);
	assert(Fire == 2 && Wanted == 1);
	Update(140ms, 1, 25);
	assert(Wanted == 2 && Fire == 2);
	Update(240ms, 2, 25);

	// No weapon confirmation, no delayed shot.
	Click.Press(300ms, Wanted);
	Update(1050ms, 1, 25);
	assert(Fire == 2 && Wanted == 2);
	Update(1100ms, 2, 25);
	// A rejected strike never retries.
	Click.Press(1200ms, Wanted);
	Update(1300ms, 1, 25);
	Update(2100ms, 1, 25);
	assert(Fire == 4 && Wanted == 2);
	Update(2200ms, 2, 25);
	Click.Press(2300ms, Wanted);
	Wanted = 3;
	Update(2310ms, 1, 25);
	assert(Wanted == 3 && Fire == 4);
	Click.Press(2400ms, Wanted);
	Click = {};
	Update(2410ms, 1, 25);
	assert(Fire == 4 && Wanted == 1);
	// A new physical click during the return must be handled immediately.
	Click.Press(2420ms, Wanted);
	Update(2420ms, 1, 25);
	Update(2440ms, 1, 26);
	assert(Fire == 6 && Wanted == 2);
	Click.Press(2441ms, Wanted);
	assert(Wanted == 1 && Click.Pending());
	Click.SelectWeapon();
	Wanted = 3;
	Update(2460ms, 1, 26);
	assert(Fire == 6 && Wanted == 3);
	for(int Counter = 0; Counter <= INPUT_STATE_MASK; Counter += 2)
	{
		Fire = Counter;
		Click = {};
		Click.Press(0ms, Wanted);
		Update(10ms, 1, 80);
		const auto Delta = CountInput(Counter, Fire);
		assert(Delta.m_Presses == 1 && Delta.m_Releases == 1 && !(Fire & 1));
	}

	// Same 50 Hz trace, authoritative weapon arrives after four ticks.
	for(int Mode = 0; Mode < 3; ++Mode)
	{
		Click = {};
		Fire = 0;
		Click.Press(0ms, Wanted);
		for(int Tick = 0; Tick <= 4; ++Tick)
		{
			const int Weapon = Mode == 0 || Tick == 4 ? 1 : 2;
			Click.Update(Tick * 20ms, Weapon, 100, Wanted, Fire, INPUT_STATE_MASK, Tick, Mode == 2);
			const int First = Mode == 0 ? 0 : Mode == 1 ? 4 : 1;
			assert(Fire == (Tick >= First ? 2 : 0));
			assert(Wanted == 1);
		}
		Update(100ms, 1, 101);
		assert(Wanted == 2 && Fire == 2);
	}

	// A stable gun uses one relative selection and one strike in the same input.
	for(int Counter = 0; Counter <= INPUT_STATE_MASK; Counter += 2)
	{
		Click = {};
		int Prev = Counter;
		Fire = Counter;
		Click.Press(0ms, Wanted);
		auto Step = [&](int Tick, int Slot, int Attack) {
			Click.Update(Tick * 20ms, Slot, Attack, Wanted, Fire, INPUT_STATE_MASK, Tick, false, &Prev);
		};
		Step(0, 2, 100);
		assert(Wanted == 0 && CountInput(Counter, Prev).m_Presses == 1);
		assert(CountInput(Counter, Fire).m_Presses == 1 && !(Fire & 1));
		const int After = Fire;
		Click.Press(1ms, Wanted);
		Step(1, 2, 100);
		assert(Wanted == 0 && Prev == After && Fire == After);
		Step(2, 1, 102);
		assert(Wanted == 2 && Prev == After && Fire == After);
	}
	int Held = 1;
	Click = {};
	Fire = 0;
	Click.Press(0ms, Wanted);
	Click.Update(0ms, 2, 1, Wanted, Fire, INPUT_STATE_MASK, 0, false, &Held);
	assert(Held == 1 && Wanted == 1 && Fire == 0);
	Click.Update(800ms, 2, 1, Wanted, Fire, INPUT_STATE_MASK, 40, false, &Held);
	assert(Wanted == 2 && Fire == 0);
}
