#ifndef GAME_CLIENT_COMPONENTS_ERO_MOTION_H
#define GAME_CLIENT_COMPONENTS_ERO_MOTION_H
#include <algorithm>

namespace EroMotion
{
	// Preserve saved Off, Balanced and Enhanced IDs.
	enum EMode { OFF, STANDARD, EXPRESSIVE, MINIMAL };
	enum ECurve { LINEAR, IN_CUBIC, OUT_CUBIC, IN_OUT_CUBIC, OUT_BACK };

	inline float Ease(float T, ECurve Curve = OUT_CUBIC, float Back = .65f)
	{
		T = std::clamp(T, 0.f, 1.f);
		const float U = 1 - T;
		switch(Curve)
		{
		case IN_CUBIC: return T * T * T;
		case OUT_CUBIC: return 1 - U * U * U;
		case IN_OUT_CUBIC: return T < .5f ? 4 * T * T * T : 1 - 4 * U * U * U;
		case OUT_BACK: return 1 - U * U * U + Back * T * U * U;
		default: return T;
		}
	}

	inline float Seconds(int Mode, float Base, int Speed)
	{
		return Mode == OFF ? 0.f : Base * (Mode == MINIMAL ? .55f : 1.f) * 100 / Speed;
	}

	inline float Reveal(double Age, float Duration, int Mode, int Speed, int Index = 0, bool Bounce = false)
	{
		if(Mode == OFF)
			return 1;
		const float Delay = Mode == EXPRESSIVE ? .024f * std::clamp(Index, 0, 3) : 0;
		const float T = (float(Age) * Speed * .01f - Delay) / Seconds(Mode, Duration, 100);
		return Ease(T, Bounce && Mode == EXPRESSIVE ? OUT_BACK : OUT_CUBIC);
	}

	// Retarget from the last displayed sample, including mid-flight reversals.
	struct CTrack
	{
		float m_From = 0, m_Value = 0, m_Target = 0;
		double m_Start = 0;

		float Update(double Now, float Target, float Duration)
		{
			if(Duration <= 0)
				m_Value = m_Target = Target;
			if(m_Target != Target)
			{
				m_From = m_Value;
				m_Start = Now;
				m_Target = Target;
			}
			if(m_Value != Target)
			{
				const float T = float(Now - m_Start) / Duration;
				m_Value = T >= 1 ? Target : m_From + (Target - m_From) * Ease(T);
			}
			return m_Value;
		}
	};
}
#endif
