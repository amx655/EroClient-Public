#ifndef ENGINE_SHARED_ERO_ANTIPING_H
#define ENGINE_SHARED_ERO_ANTIPING_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace EroAntiPing
{
	// Preserve alpha.4 config values 0 (off) and 1 (on).
	enum EProfile { CLASSIC, ADAPTIVE, RESPONSIVE };
	inline int g_Profile = CLASSIC;

	struct CNetwork
	{
		int64_t m_Last = -1, m_LastPing = -1, m_LastSpike = -1;
		int m_Extra = 0, m_Stable = 0;
		float m_Pressure = 0;
		bool m_Sustained = false;

		void Sample(int64_t Now, int Age, int Jitter, int64_t PingStamp = -1)
		{
			if(m_Last >= 0 && (Now < m_Last || Now - m_Last > 1500))
				*this = {};
			if(m_Last >= 0 && Now - m_Last < 200)
				return;
			m_Last = Now;
			// A cached Diagnostics+ measurement is evidence only once.
			if(PingStamp >= 0 && Jitter >= 0)
			{
				if(PingStamp == m_LastPing)
					Jitter = -1;
				m_LastPing = PingStamp;
			}
			const float Load = std::max(std::clamp((Age - 60) / 100.f, 0.f, 1.f),
				std::clamp((Jitter - 3) / 20.f, 0.f, 1.f));
			if(Load >= .2f)
			{
				m_Sustained = m_LastSpike >= 0 && Now - m_LastSpike <= 1200;
				m_LastSpike = Now;
			}
			else if(Now - m_LastSpike > 1200)
				m_Sustained = false;

			const float Gain = Load > m_Pressure ? (m_Sustained ? .5f : .2f) : .3f;
			m_Pressure += (Load - m_Pressure) * Gain;
			const float Target = 8 * m_Pressure;
			// Separate rise/fall thresholds and require two quiet samples to fall.
			if(m_Sustained && Load >= .2f && Target >= m_Extra + .8f && m_Extra < 8)
				++m_Extra;
			if(m_Extra > 0 && Target <= m_Extra - .8f)
			{
				if(++m_Stable >= 2)
				{
					--m_Extra;
					m_Stable = 0;
				}
			}
			else
				m_Stable = 0;
		}

		int Margin(int Base) const { return std::clamp(Base + m_Extra, 1, 300); }
	};

	struct CAutoMargin
	{
		bool m_Enabled = false;
		bool m_Supported = false;
		int m_Applied = 0;
		int64_t m_Last = -1;

		void Reset()
		{
			m_Applied = 0;
			m_Last = -1;
		}

		void Enable(bool Enabled)
		{
			if(m_Enabled != Enabled)
				Reset();
			m_Enabled = Enabled;
		}

		void Update(int64_t Now, bool Supported, int TargetExtra)
		{
			m_Supported = Supported;
			if(!Supported || !m_Enabled)
			{
				Reset();
				return;
			}
			if(m_Last < 0 || Now < m_Last)
				m_Last = Now;
			if(Now - m_Last < 200)
				return;
			m_Last = Now;
			m_Applied += std::clamp(std::clamp(TargetExtra, 0, 8) - m_Applied, -1, 1);
		}

		int Value(int Manual, bool Supported) const
		{
			if(!Supported)
				return 10;
			return std::clamp(Manual + (m_Enabled ? m_Applied : 0), 1, 300);
		}
	};

	inline CAutoMargin g_Margin;

	struct CCorrection
	{
		float m_X = 0, m_Y = 0;
		int64_t m_Start = 0;
		int m_Duration = 0;

		float Weight(int64_t Now) const
		{
			if(!m_Duration || Now < m_Start || Now - m_Start >= m_Duration)
				return 0;
			const float Remaining = 1.f - float(Now - m_Start) / m_Duration;
			return Remaining;
		}

		void Correct(int64_t Now, float X, float Y, float Pressure, int Profile = ADAPTIVE)
		{
			const float Sq = X * X + Y * Y;
			if(Profile == CLASSIC || !std::isfinite(Sq) || Sq >= 96 * 96)
			{
				*this = {};
				return;
			}
			if(Sq < .01f)
				return;
			// Keep continuity on reversals. Damp repeated same-sign errors to prevent drift.
			const float Left = Weight(Now);
			X += m_X * Left * (X * m_X < 0.f ? 1.f : .5f);
			Y += m_Y * Left * (Y * m_Y < 0.f ? 1.f : .5f);
			const bool Fast = Profile == RESPONSIVE;
			const float Limit = Fast ? 16.f : 20.f;
			const float Scale = Limit / std::max(Limit, std::sqrt(X * X + Y * Y));
			m_X = X * Scale;
			m_Y = Y * Scale;
			m_Start = Now;
			const int SizeMs = Sq > 256 ? 10 : (Sq > 64 ? 5 : 0);
			m_Duration = (Fast ? 30 : 40 + int(15 * std::clamp(Pressure, 0.f, 1.f))) + SizeMs;
		}
	};

	inline CNetwork g_Network;
}

#endif
