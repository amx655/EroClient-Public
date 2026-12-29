#ifndef ENGINE_CLIENT_SOUND_MIX_H
#define ENGINE_CLIENT_SOUND_MIX_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace SoundMix
{
struct CFrame
{
	int64_t m_Left, m_Right;
};

inline float Pan(float Offset, int Mode, int Strength)
{
	const float X = std::clamp(Offset, 0.f, 1.f);
	if(!Mode)
		return X;
	// Preserve the near ear. Soft keeps some signal in both ears.
	return (Mode == 1 ? X * (2.f - X) : .6f * X * X * (3.f - 2.f * X)) * (Strength / 100.f);
}

// Linked stereo gain, instantaneous peak control and gradual recovery.
// No lookahead, no audio queue and no gain above unity.
class CPeak
{
	float m_Gain = 1.f;

public:
	void Reset() { m_Gain = 1.f; }
	float Gain(float Left, float Right, float Knee, float Ceiling, float Release)
	{
		const float Peak = std::max(std::abs(Left), std::abs(Right));
		float Target = 1.f;
		if(Peak > Knee)
		{
			const float Excess = Peak - Knee;
			const float Headroom = Ceiling - Knee;
			Target = (Knee + Headroom * Excess / (Headroom + Excess)) / Peak;
		}
		m_Gain = std::min(Target, m_Gain + (1.f - m_Gain) * Release);
		return m_Gain;
	}
};

inline short Clamp(int64_t Sample)
{
	return static_cast<short>(std::clamp<int64_t>(Sample, -32768, 32767));
}
}
#endif
