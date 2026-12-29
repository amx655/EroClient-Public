#include <game/client/components/ero_weapon_motion.h>
#include <cassert>
#include <cmath>

int main()
{
	using namespace EroWeaponMotion;
	struct CKey { float m_Time; };
	struct CSeq { int m_NumFrames; CKey m_aFrames[4]; };
	const CSeq Seq{4, {{0}, {.3f}, {.5f}, {1}}};
	for(const auto &Key : Seq.m_aFrames)
		assert(Swing(Seq, Key.m_Time, 100) == Key.m_Time);
	for(int Fps : {30, 60, 144, 240})
	{
		CSwitch Motion;
		assert(Motion.Scale(0, 1, 0, 0, 0, 100) == 1);
		float Last = 0;
		for(int i = 0; i <= Fps; ++i)
		{
			const double T = double(i) / Fps;
			const float Scale = Motion.Scale(1, 1, T, 0, 0, 100);
			assert(std::abs(Scale - (1 - .16 * std::pow(std::max(0., 1 - 10 * T), 2))) < .00001);
			const float Phase = Swing(Seq, T, 100);
			assert(Phase >= Last && Phase <= 1);
			Last = Phase;
			assert(Flash(1, 3, T * 5, 3) < 3);
		}
		for(int i = 0; i < 50; ++i)
			assert(Motion.Scale(i % 2, 1, 1. + double(i) / Fps, 0, 0, 100) < 1);
		const double Now = 1. + 50. / Fps;
		assert(Motion.Scale(2, 2, Now, 0, 0, 100) == 1);
		assert(Motion.Scale(3, 2, Now, 500, 0, 100) == 1);
		Motion = {};
		assert(Motion.Scale(1, 2, Now, 500, 0, 100) == 1);
	}
}
