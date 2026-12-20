#ifndef ENGINE_SHARED_ERO_NETWORK_H
#define ENGINE_SHARED_ERO_NETWORK_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

namespace EroNetwork
{
	struct CSettings
	{
		int m_Profile = -1, m_Auto = 0, m_Manual = 10, m_Anti = 0, m_Players = 1;
		bool Valid() const
		{
			return m_Profile >= 0 && m_Profile <= 2 && (m_Auto == 0 || m_Auto == 1) &&
				m_Manual >= 1 && m_Manual <= 300 && (m_Anti == 0 || m_Anti == 1) && m_Players >= 0 && m_Players <= 3;
		}
		bool operator==(const CSettings &) const = default;
	};

	struct CResult
	{
		int m_Rtt = -1, m_Jitter = -1, m_Age = -1, m_Peak = -1, m_Margin = -1, m_Count = 0;
		bool Valid() const
		{
			return m_Count >= 100 && m_Count <= 151 && m_Rtt >= -1 && m_Rtt <= 600000 &&
				m_Jitter >= -1 && m_Jitter <= 999 && m_Age >= 0 && m_Age <= m_Peak &&
				m_Peak <= 600000 && m_Margin >= 0 && m_Margin <= 300;
		}
	};
	inline std::array<CSettings, 4> g_aRegions{};
	inline std::array<CResult, 3> g_aResults{};

	struct CSample
	{
		int64_t m_Time = -1;
		int m_Age = -1, m_Jitter = -1, m_Margin = -1;
	};

	struct CMonitor
	{
		std::array<CSample, 300> m_aHistory{};
		int m_Next = 0, m_Tick = -1, m_Previous = -1, m_Jitter = -1, m_Rtt = -1;
		int64_t m_Last = -1, m_Change = -1, m_RttTime = -1, m_Start = -1;
		CSettings m_Settings{};
		enum EStatus { IDLE, RUNNING, SAVED, INTERRUPTED } m_Status = IDLE;

		void Reset()
		{
			const bool Running = m_Status == RUNNING;
			*this = {};
			if(Running)
				m_Status = INTERRUPTED;
		}

		void Start(int64_t Now, CSettings Settings)
		{
			m_Settings = Settings;
			m_Start = Now;
			m_Status = RUNNING;
		}

		// Snapshot ping is not an independent RTT probe. Count only changes.
		void Observe(int64_t Now, int Tick, int Ping, int Age, int Margin, CSettings Settings)
		{
			if(m_Status == RUNNING && (Settings != m_Settings || (m_Last >= 0 && Now - m_Last > 1000)))
				m_Status = INTERRUPTED;
			if(m_Last >= 0 && Now - m_Last < 200)
				return;
			m_Last = Now;
			int Step = -1;
			if(Tick > m_Tick && Ping >= 0 && Ping <= 999)
			{
				m_Tick = Tick;
				if(Ping != m_Previous)
				{
					if(m_Previous >= 0 && Now - m_Change < 2500)
						Step = std::abs(Ping - m_Previous);
					m_Change = Now;
					m_Previous = Ping;
					m_Jitter = Step;
				}
			}
			if(Now - m_Change >= 2500)
				m_Jitter = -1;
			m_aHistory[m_Next] = {Now, Age >= 0 && Age <= 600000 ? Age : -1, Step, Margin};
			m_Next = (m_Next + 1) % m_aHistory.size();
			if(m_Status != RUNNING || Now - m_Start < 30000)
				return;

			int64_t Ages = 0;
			int Sum = 0, Steps = 0, Margins = 0;
			CResult Out;
			for(const auto &S : m_aHistory)
			{
				if(S.m_Time < m_Start || S.m_Time > m_Start + 30000 || S.m_Age < 0 || S.m_Margin < 0)
					continue;
				++Out.m_Count;
				Ages += S.m_Age;
				Margins += S.m_Margin;
				Out.m_Peak = std::max(Out.m_Peak, S.m_Age);
				if(S.m_Jitter >= 0)
				{
					Sum += S.m_Jitter;
					++Steps;
				}
			}
			if(m_RttTime >= m_Start && m_RttTime <= m_Start + 30000)
				Out.m_Rtt = m_Rtt;
			if(Steps)
				Out.m_Jitter = (Sum + Steps / 2) / Steps;
			if(Out.m_Count)
			{
				Out.m_Age = int((Ages + Out.m_Count / 2) / Out.m_Count);
				Out.m_Margin = (Margins + Out.m_Count / 2) / Out.m_Count;
			}
			m_Status = INTERRUPTED;
			if(Out.Valid() && Settings.Valid())
			{
				g_aResults[Settings.m_Profile] = Out;
				m_Status = SAVED;
			}
		}
	};
	inline CMonitor g_Live;
	inline int g_CurrentMargin = -1;
}
#endif
