#include <game/client/components/ero_motion.h>
#include <cassert>
#include <cmath>

int main()
{
	using namespace EroMotion;
	for(auto Curve : {LINEAR, IN_CUBIC, OUT_CUBIC, IN_OUT_CUBIC, OUT_BACK})
	{
		assert(Ease(-1, Curve) == 0 && Ease(2, Curve) == 1);
		assert(std::isfinite(Ease(.5f, Curve)));
	}
	for(int Mode : {OFF, MINIMAL, STANDARD, EXPRESSIVE})
		for(int Speed : {50, 100, 200})
		{
			assert(Reveal(1, .22f, Mode, Speed, 100) == 1);
			assert(Reveal(0, .2f, Mode, Speed) == (Mode == OFF ? 1 : 0));
			assert((Reveal(.01, .22f, Mode, Speed, 2) == 0) == (Mode == EXPRESSIVE));
			CTrack Track;
			for(int i = 0; i < 1000; ++i)
			{
				const float Before = Track.m_Value;
				const float Value = Track.Update(i * .005, i % 2, Seconds(Mode, .16f, Speed));
				assert(Mode == OFF ? Value == i % 2 : Value == Before);
				Track.Update(i * .005 + .004, i % 2, Seconds(Mode, .16f, Speed));
			}
			assert(Track.Update(6, 1, .16f) == 1);
			assert(Track.Update(6, 0, 0) == 0);
		}
	assert(Reveal(.18, .2f, EXPRESSIVE, 100, 0, true) > 1);
	assert(Reveal(.18, .2f, STANDARD, 100, 0, true) <= 1);
	assert(Seconds(MINIMAL, .2f, 100) < Seconds(STANDARD, .2f, 100));
}
