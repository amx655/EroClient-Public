#ifndef GAME_CLIENT_COMPONENTS_ERO_LAB_H
#define GAME_CLIENT_COMPONENTS_ERO_LAB_H

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace EroLab
{
	// Main thread only. In particular, do not use time_get(), which can be
	// constant throughout an entire update.
	inline int64_t Clock()
	{
		return std::chrono::duration_cast<std::chrono::nanoseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	struct CTiming
	{
		int64_t m_Total = 0, m_Peak = 0;
		int m_Calls = 0;
		void Add(int64_t Ns)
		{
			m_Total += Ns;
			m_Peak = std::max(m_Peak, Ns);
			++m_Calls;
		}
		double MeanUs() const { return m_Calls ? m_Total / (1000. * m_Calls) : 0; }
	};
	struct CRow
	{
		CTiming m_Update, m_Render;
		int64_t Cost() const { return m_Update.m_Total + m_Render.m_Total; }
	};
	struct CProfiler
	{
		static constexpr int LIMIT = 96;
		struct CSnapshot
		{
			std::array<CRow, LIMIT> m_Rows{};
			std::array<int, LIMIT> m_Order{};
			int64_t m_Elapsed = 0;
			int m_Frames = 0;
		};
		const char *m_apNames[LIMIT]{};
		int m_Count = 0;
		bool m_Active = false;
		CSnapshot m_Live;
		std::array<CSnapshot, 8> m_History{};
		int m_Last = 0, m_Size = 0;
		int64_t m_Since = 0;

		void Set(bool Active)
		{
			if(m_Active == Active)
				return;
			m_Active = Active;
			if(Active)
			{
				m_Size = m_Last = 0;
				m_Live = {};
				m_Since = Clock();
			}
		}

		void Frame(int64_t Now)
		{
			++m_Live.m_Frames;
			if(Now - m_Since < 1000000000)
				return;
			m_Live.m_Elapsed = Now - m_Since;
			for(int i = 0; i < m_Count; ++i)
				m_Live.m_Order[i] = i;
			std::sort(m_Live.m_Order.begin(), m_Live.m_Order.begin() + m_Count, [&](int A, int B) {
				return m_Live.m_Rows[A].Cost() > m_Live.m_Rows[B].Cost();
			});
			m_Last = (m_Last + 1) % int(m_History.size());
			m_Size = std::min(int(m_History.size()), m_Size + 1);
			m_History[m_Last] = m_Live;
			m_Live = {};
			m_Since = Now;
		}
		const CSnapshot &Get(int Age) const
		{
			return m_History[(m_Last + int(m_History.size()) - Age) % int(m_History.size())];
		}
	};

	struct CResult
	{
		double m_Fps = 0, m_Low = 0, m_Tail = 0;
		float m_P95 = 0, m_P99 = 0;
		int m_Count = 0, m_Spikes = 0;
		void Measure(float *pMs, int N, int Threshold)
		{
			*this = {};
			if(N <= 0)
				return;
			m_Count = N;
			std::sort(pMs, pMs + N);
			m_P95 = pMs[(95 * N - 1) / 100];
			m_P99 = pMs[(99 * N - 1) / 100];
			double Sum = 0;
			for(int i = 1; i <= N; ++i)
			{
				const float Ms = pMs[N - i];
				Sum += Ms;
				m_Spikes += Ms > Threshold;
				if(i == (N + 99) / 100)
					m_Low = 1000. * i / Sum;
				if(i == (N + 999) / 1000)
					m_Tail = 1000. * i / Sum;
			}
			m_Fps = 1000. * N / Sum;
		}
	};

	struct CBenchmark
	{
		static constexpr int RUNS = 3;
		std::array<float, 65536> m_Samples{};
		CResult m_aResults[RUNS]{};
		int m_Count = 0, m_Done = 0, m_Threshold = 25, m_Width = 0, m_Height = 0;
		bool m_Active = false, m_Aborted = false;
		int64_t m_Start = 0, m_Last = 0;
		double m_Seconds = 0;
		void Start(int W, int H, int Threshold)
		{
			m_Count = m_Done = 0;
			m_Start = m_Last = 0;
			m_Seconds = 0;
			m_Width = W;
			m_Height = H;
			m_Threshold = Threshold;
			m_Aborted = false;
			m_Active = true;
		}
		void Cancel()
		{
			m_Active = false;
			m_Aborted = true;
		}
		void Frame(int64_t Now)
		{
			if(!m_Active)
				return;
			if(!m_Start)
				m_Start = Now;
			m_Seconds = double(Now - m_Start) / 1e9;
			if(m_Seconds < 2.)
				return;
			if(m_Last && Now > m_Last)
			{
				if(m_Count == int(m_Samples.size()))
				{
					Cancel();
					return;
				}
				m_Samples[m_Count++] = float(Now - m_Last) / 1e6f;
				if(Now - m_Start >= 10000000000LL)
				{
					m_aResults[m_Done++].Measure(m_Samples.data(), m_Count, m_Threshold);
					m_Count = 0;
					m_Start = m_Last = 0;
					m_Seconds = 0;
					m_Active = m_Done < RUNS;
					return;
				}
			}
			m_Last = Now;
		}
	};
	inline CProfiler Profile;
	struct CBlackBox
	{
		enum { FRAME = 1, NETWORK = 2, FOCUS = 4, CONNECT = 8, LOAD = 16, UNKNOWN = 32 };
		struct CSample
		{
			int64_t m_Time = 0;
			float m_Peak = 0, m_Normal = 0;
			int m_ReceiveAge = -1;
			bool m_Drop = false;
			int m_Ping = -1, m_Change = 0, m_Frames = 0, m_Spikes = 0, m_Flags = 0;
			int m_Base = -1, m_Jitter = -1, m_Count = 0, m_Threshold = 0;
		};
		// 10 samples/s with spare slots for context transitions.
		static constexpr int SIZE = 1280, WINDOW = 30000, HISTORY = 120000;
		int64_t m_Gameplay = -1, m_LastPing = -1, m_LastFrame = -1;
		int m_Cached = -1, m_Tick = -1, m_Connection = -1, m_Warm = 0, m_Slow = 0;
		float m_FrameBase = 0, m_Current = 0;
		bool m_Gap = false;
		float m_AgeBase = 40;
		static bool IsContext(int Flags) { return Flags == FOCUS || Flags == LOAD || Flags == CONNECT; }
		int64_t Preferred(int64_t Now) const
		{
			return Event(Now, m_Gameplay) ? m_Gameplay : m_Latest;
		}
		std::array<CSample, SIZE> m_Data{};
		int64_t m_Seq = -1, m_Latest = -1, m_LastIssue = -1, m_NextAlert = 0, m_Until = 0;
		int m_Previous = -1, m_Count = 0, m_Context = 0;
		float m_Base = 0, m_Jitter = 0;
		bool m_Unstable = false, m_Background = false, m_Detail = false, m_Vsync = false;
		// Callers supply static localization keys.
		const char *m_apNotices[4]{};
		int m_NumNotices = 0;
		bool m_Enabled = false, m_Alerts = false;

		const char *Reason(int Flags) const
		{
			switch(Flags)
			{
			case FRAME: return "Long frame. Local delay likely (medium).";
			case NETWORK: return "Ping changed. Network instability possible (medium).";
			case FRAME | NETWORK: return "Mixed signals. Cause unclear (low).";
			case FOCUS: return "Window inactive or restored (Alt+Tab / minimize).";
			case CONNECT: return "Connection transition, excluded from gameplay.";
			case LOAD: return "Map loading or entry, excluded from gameplay.";
			case UNKNOWN: return "Long frame. No fresh ping to compare (low).";
			default: return "No recent evidence of lag.";
			}
		}
		const char *Diagnosis(const CSample &S) const
		{
			if(S.m_ReceiveAge >= 0)
				return S.m_Spikes ? Reason(FRAME | NETWORK) : "Receive pause detected. Cause uncertain.";
			if(S.m_Flags >= FOCUS)
				return Reason(S.m_Flags);
			if(S.m_Count < 5)
				return S.m_Flags == FRAME ? "Long frame; insufficient ping history (low)." :
					S.m_Flags == NETWORK ? "Ping step; baseline forming (low)." : Reason(S.m_Flags);
			if(S.m_Flags == FRAME && S.m_Spikes > 1 && S.m_Jitter >= 0 && S.m_Jitter < 10)
				return "Repeated long frames, steady ping (high local evidence).";
			if(S.m_Flags == (FRAME | NETWORK) && S.m_Count >= 10)
				return "Frame and ping anomalies coincide (medium).";
			return Reason(S.m_Flags);
		}
		const char *Advice(int Flags) const
		{
			if(Flags == FRAME || Flags == UNKNOWN)
			{
				if(m_Vsync)
					return "Test VSync off for less waiting; tearing may appear.";
				if(m_Detail)
					return "Try lower map detail; fewer decorative layers and sounds.";
				return "Check Profiler briefly; measurement adds CPU work.";
			}
			if(Flags == NETWORK)
				return "Pause downloads and compare wired ping to check congestion.";
			if(Flags == (FRAME | NETWORK))
				return "Test offline to separate frame delays from ping changes.";
			if(Flags)
				return "Recheck during focused gameplay before tuning.";
			return "Keep settings unchanged until a spike is recorded.";
		}
		const CSample *Event(int64_t Now, int64_t Id) const
		{
			if(Id < 0 || Id > m_Seq || m_Seq - Id >= SIZE)
				return nullptr;
			const auto &S = m_Data[Id % SIZE];
			return S.m_Flags && Now - S.m_Time < HISTORY ? &S : nullptr;
		}
		int64_t Find(int64_t Now, int64_t Start, int Step = -1) const
		{
			for(auto i = Start; i >= 0 && i <= m_Seq && m_Seq - i < SIZE; i += Step)
				if(Event(Now, i))
					return i;
			return -1;
		}
		int Recent(int64_t Now, int Seconds) const
		{
			int Flags = 0;
			for(int i = 0; i < SIZE && i <= m_Seq; ++i)
			{
				const auto &S = m_Data[(m_Seq - i) % SIZE];
				if(Now - S.m_Time >= Seconds * 1000)
					break;
				if(!IsContext(S.m_Flags))
					Flags |= S.m_Flags == UNKNOWN ? FRAME : S.m_Flags;
			}
			return Flags;
		}
		const char *Explain(int64_t Now) const
		{
			if(!m_Enabled)
				return "Enable BlackBox in Performance+.";
			const auto *pLast = Event(Now, Preferred(Now));
			if(!pLast)
				return Reason(0);
			if(Now - pLast->m_Time >= WINDOW)
				return "Quiet for 30 s. See the saved event in Diagnostics+.";
			return Diagnosis(*pLast);
		}
		void Notify(int64_t Now, const char *pText)
		{
			AdvanceNotice(Now);
			for(int i = 0; i < m_NumNotices; ++i)
				if(std::strcmp(m_apNotices[i], pText) == 0)
					return;
			if(!m_NumNotices)
				m_Until = Now + 4000;
			if(m_NumNotices == 4)
			{
				m_apNotices[1] = m_apNotices[2];
				m_apNotices[2] = m_apNotices[3];
				--m_NumNotices;
			}
			m_apNotices[m_NumNotices++] = pText;
		}
		void AdvanceNotice(int64_t Now)
		{
			if(!m_NumNotices || Now < m_Until)
				return;
			--m_NumNotices;
			for(int i = 0; i < m_NumNotices; ++i)
				m_apNotices[i] = m_apNotices[i + 1];
			m_Until = m_NumNotices ? Now + 4000 : 0;
		}
		void Reset()
		{
			const bool Enabled = m_Enabled, Alerts = m_Alerts;
			*this = {};
			m_Enabled = Enabled;
			m_Alerts = Alerts;
		}
		void Transition(int64_t Now, int Context)
		{
			m_Context = Context;
			ResetNetwork();
			m_Current = m_FrameBase = 0;
			m_Warm = m_Slow = 0;
			m_LastFrame = -1;
			if(Context)
			{
				auto &S = m_Data[++m_Seq % SIZE];
				S = {};
				S.m_Time = Now;
				S.m_Flags = Context;
				m_Latest = m_Seq;
			}
		}
		// The scoreboard may repeat cached latency across many new snapshots.
		// Treat the first value as a reference only, then accept changes once.
		int FreshPing(int Tick, int Value, int Connection)
		{
			if(Connection != m_Connection || Tick < m_Tick)
			{
				ResetNetwork();
				m_Connection = Connection;
			}
			if(Tick <= m_Tick || Value < 0 || Value > 999)
				return -1;
			m_Tick = Tick;
			const bool Changed = m_Cached >= 0 && m_Cached != Value;
			m_Cached = Value;
			return Changed ? Value : -1;
		}
		void ResetNetwork()
		{
			m_Previous = m_Cached = m_Tick = -1;
			m_LastPing = -1;
			m_Count = 0;
			m_Jitter = m_Base = 0;
			m_Gap = false;
			m_AgeBase = 40;
		}
		bool HasPing(int64_t Now) const
		{
			return m_LastPing >= 0 && Now - m_LastPing < 2500;
		}
		void Push(int64_t Now, float Ms, int Ping, int Threshold, int ReceiveAge = -1)
		{
			if(m_Context || m_Background)
			{
				if(!m_Context)
					Transition(Now, FOCUS);
				auto &S = m_Data[m_Seq % SIZE];
				S.m_Time = Now;
				S.m_Peak = std::max(S.m_Peak, Ms);
				++S.m_Frames;
				if(!m_Background)
					m_Context = 0;
				return;
			}
			if(m_Seq < 0 || m_Data[m_Seq % SIZE].m_Time / 100 != Now / 100 || IsContext(m_Data[m_Seq % SIZE].m_Flags))
			{
				auto &New = m_Data[++m_Seq % SIZE];
				New = {};
				New.m_Threshold = Threshold;
				New.m_Normal = m_FrameBase;
			}
			auto &S = m_Data[m_Seq % SIZE];
			S.m_Time = Now;
			S.m_Peak = std::max(Ms, S.m_Peak);
			++S.m_Frames;

			if(Ping >= 0)
			{
				if(!HasPing(Now))
				{
					m_Previous = -1;
					m_Count = 0;
					m_Base = float(Ping);
					m_Jitter = 0;
				}
				const int Step = m_Previous < 0 ? 0 : std::abs(Ping - m_Previous);
				const float Delta = Ping - m_Base;
				const bool Spike = Step > 0 && (Delta >= 40 || (m_Count >= 4 && Delta >= std::max(12.f, m_Base * .35f)));
				const bool Variable = m_Count >= 4 && Step >= 15 && m_Jitter >= 6 && Step >= m_Base * .2f;
				m_Jitter += (Step - m_Jitter) * .25f;
				m_Count = std::min(600, m_Count + 1);
				if(!(S.m_Flags & NETWORK) || Ping > S.m_Ping)
				{
					S.m_Change = Step;
					S.m_Base = int(m_Base + .5f);
					S.m_Ping = Ping;
					S.m_Count = m_Count;
					S.m_Jitter = m_Count > 1 ? int(m_Jitter + .5f) : -1;
				}
				if(Spike || Variable)
					S.m_Flags |= NETWORK;
				m_Base += std::clamp(Delta, -20.f, 20.f) * .12f;
				m_Previous = Ping;
				m_LastPing = Now;
			}
			else if(HasPing(Now) && S.m_Ping < 0)
			{
				S.m_Ping = m_Previous;
				S.m_Base = int(m_Base + .5f);
				S.m_Count = m_Count;
				S.m_Jitter = m_Count > 1 ? int(m_Jitter + .5f) : -1;
				S.m_Change = -1;
			}
			// A stalled render loop can itself delay network processing.
			// Record only a rising edge, never infer dropped datagrams.
			if(ReceiveAge >= 0)
			{
				const bool Gap = ReceiveAge >= std::max(180.f, 5 * m_AgeBase);
				if(Gap && !m_Gap && Ms < 100)
				{
					S.m_ReceiveAge = ReceiveAge;
					S.m_Flags |= NETWORK;
				}
				if(!Gap && S.m_Frames == 1)
					m_AgeBase += (ReceiveAge - m_AgeBase) * .05f;
				m_Gap = Gap;
			}

			// A fixed low cap is normal. Require a rise above the learned
			// frame interval, or several moderately slow frames in a row.
			if(Ms > 0 && std::isfinite(Ms))
			{
				const bool Ready = m_Warm >= 12;
				const bool Slow = Ready && Ms >= m_FrameBase * 1.6f && Ms >= m_FrameBase + 3;
				m_Slow = Slow ? std::min(4, m_Slow + 1) : 0;
				const bool Spike = (Ms >= Threshold && (Ms >= 50 || m_Warm > 0) && (!m_Warm || Ms > m_FrameBase * 1.3f)) ||
					(Ready && Ms >= 10 && Ms >= m_FrameBase * 2.5f);
				if(Spike || m_Slow == 4)
				{
					++S.m_Spikes;
					S.m_Drop |= m_Slow == 4;
				}
				if(!m_Warm && Ms < 100)
					m_FrameBase = Ms;
				if(m_Warm || Ms < 100)
				{
					m_FrameBase += std::clamp(Ms - m_FrameBase, -m_FrameBase * .5f, m_FrameBase * .5f) * .025f;
					m_Warm = std::min(12, m_Warm + 1);
				}
				m_Current += (Ms - m_Current) * (m_Current ? .1f : 1.f);
				m_LastFrame = Now;
			}
			if(S.m_Spikes)
				S.m_Flags = (S.m_Flags & NETWORK) ? FRAME | NETWORK : S.m_Ping < 0 ? UNKNOWN : FRAME;
			if(S.m_Flags)
			{
				m_Gameplay = m_Latest = m_Seq;
				m_LastIssue = Now;
			}
			const bool Bad = m_LastIssue >= 0 && Now - m_LastIssue < WINDOW;
			if(Bad != m_Unstable)
			{
				m_Unstable = Bad;
				if(m_Alerts && Now >= m_NextAlert)
				{
					Notify(Now, Bad ? Diagnosis(S) : "Stable for 30 seconds.");
					m_NextAlert = Now + 5000;
				}
			}
		}
	};
	inline CBlackBox Box;

	inline CBenchmark Bench;
}
#endif
