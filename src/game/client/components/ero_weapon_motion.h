#ifndef GAME_CLIENT_COMPONENTS_ERO_WEAPON_MOTION_H
#define GAME_CLIENT_COMPONENTS_ERO_WEAPON_MOTION_H

#include <algorithm>

namespace EroWeaponMotion
{
// Only change the phase inside an authored swing segment. Preserve all
// keyframes and never interpolate the aim vector or the projectile angle.
template<typename T>
float Swing(const T &Sequence, float Time, int Strength)
{
	if(!Strength || Time <= 0 || Time >= 1)
		return Time;
	for(int i = 1; i < Sequence.m_NumFrames; ++i)
	{
		const float A = Sequence.m_aFrames[i - 1].m_Time;
		const float B = Sequence.m_aFrames[i].m_Time;
		if(Time <= A || Time >= B)
			continue;
		const float U = (Time - A) / (B - A);
		return Time + (B - A) * U * (1 - U) * (2 * U - 1) * (Strength * .01f);
	}
	return Time;
}

inline int Flash(int Attack, int Id, float Ticks, int Count)
{
	const unsigned Phase = static_cast<unsigned>(std::clamp(Ticks, 0.f, 10.f));
	return (unsigned(Attack) * 2654435761u + unsigned(Id) * 17u + Phase) % unsigned(Count);
}

struct CSwitch
{
	int m_Weapon = -1, m_Attack = 0;
	double m_Last = 0, m_Start = -1;
	float m_X = 0, m_Y = 0;

	float Scale(int Weapon, int Attack, double Now, float X, float Y, int Strength)
	{
		const float Dx = X - m_X, Dy = Y - m_Y;
		if(m_Weapon < 0 || Now < m_Last || Now - m_Last > .2 || Dx * Dx + Dy * Dy > 128 * 128 || Attack != m_Attack)
			m_Start = -1;
		else if(Weapon != m_Weapon)
			m_Start = Now;
		m_Weapon = Weapon;
		m_Attack = Attack;
		m_Last = Now;
		m_X = X;
		m_Y = Y;
		if(m_Start < 0 || Now - m_Start >= .10)
			return 1.f;
		const float T = float((Now - m_Start) * 10);
		return 1.f - Strength * .0016f * (1 - T) * (1 - T);
	}
};
}
#endif
