#ifndef GAME_CLIENT_COMPONENTS_ERO_REVIEW_H
#define GAME_CLIENT_COMPONENTS_ERO_REVIEW_H

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace EroReview
{
	// Local snapshots only. Never infer a finish from the clock disappearing.
	struct CAttempt
	{
		char m_aMap[128]{};
		int m_Elapsed = 0, m_Finish = 0, m_Freezes = 0, m_FrozenMs = 0, m_Restarts = 0;
		bool Valid() const
		{
			return !m_aMap[127] && m_Elapsed >= -1 && m_Finish >= 0 && m_Freezes >= -1 && m_FrozenMs >= -1 && m_Restarts >= -1;
		}
	};
	struct CArchive
	{
		CAttempt m_aRuns[64]{};
		int m_Count = 0;
		void Push(const CAttempt &A)
		{
			std::memmove(m_aRuns + 1, m_aRuns, std::min(63, m_Count) * sizeof(A));
			m_aRuns[0] = A;
			m_Count = std::min(64, m_Count + 1);
		}
		int Best(const char *pMap) const
		{
			int Time = 0;
			for(int i = 0; i < m_Count; ++i)
			{
				const auto &A = m_aRuns[i];
				if(A.m_Finish && (!Time || A.m_Finish < Time) && !std::strcmp(A.m_aMap, pMap))
					Time = A.m_Finish;
			}
			return Time;
		}
	};
	struct CTracker
	{
		CAttempt m_Run{};
		int m_Start = -1, m_LastTick = -1, m_Owner = -1, m_Restarts = 0;
		int m_ClosedStart = -1, m_LastFinish = -1;
		bool m_Frozen = false, m_Seen = false, m_Retry = false, m_Awaiting = false;
		int64_t m_FrozenTicks = 0;
		bool Active() const { return m_Start >= 0; }
		void Interrupt(CArchive &Log, bool Retry)
		{
			if(!Active())
				return;
			Log.Push(m_Run);
			m_ClosedStart = m_Start;
			m_Start = -1;
			m_Retry = Retry;
			m_Awaiting = !Retry;
		}
		void Sample(CArchive &Log, const char *pMap, int Owner, int Tick, int Speed, int Start, bool Known, bool Frozen)
		{
			if(Speed <= 0 || Tick < 0 || Start > Tick)
				return;
			if(m_Owner != Owner)
			{
				Interrupt(Log, false);
				*this = {};
				m_Owner = Owner;
			}
			if(Start < 0)
			{
				Interrupt(Log, false);
				return;
			}
			if(Start == m_ClosedStart || (Active() && Tick <= m_LastTick))
				return;
			if(Start != m_Start)
			{
				Interrupt(Log, true);
				if(m_Retry || m_Awaiting)
					++m_Restarts;
				m_Retry = m_Awaiting = false;
				m_Run = {};
				std::memcpy(m_Run.m_aMap, pMap, std::min(std::strlen(pMap), sizeof(m_Run.m_aMap) - 1));
				m_Run.m_Restarts = m_Restarts;
				m_Start = Start;
				m_LastFinish = -1;
				m_LastTick = Tick;
				m_FrozenTicks = 0;
				m_Frozen = m_Seen = false;
				if(Tick - Start > Speed)
					Known = false; // joined mid-run
			}
			const int Delta = Tick - m_LastTick;
			if(!Known || Delta > Speed || (!m_Seen && Frozen))
				m_Run.m_Freezes = m_Run.m_FrozenMs = -1;
			if(m_Run.m_Freezes >= 0)
			{
				if(m_Frozen)
					m_FrozenTicks += Delta;
				if(Frozen && !m_Frozen)
					++m_Run.m_Freezes;
				m_Run.m_FrozenMs = Ms(m_FrozenTicks, Speed);
			}
			m_Run.m_Elapsed = Ms(Tick - Start, Speed);
			m_LastTick = Tick;
			m_Frozen = Frozen;
			m_Seen = true;
		}
		static int Ms(int64_t Ticks, int Speed)
		{
			return int(std::min<int64_t>(2147483647, Ticks * 1000 / Speed));
		}
		bool Finish(CArchive &Log, const char *pMap, int Time)
		{
			if(Time <= 0 || (!Active() && m_LastFinish == Time))
				return false;
			if(Active())
			{
				m_Run.m_Finish = Time;
				Log.Push(m_Run);
				m_ClosedStart = m_Start;
				m_Start = -1;
			}
			else if(m_Awaiting && Log.m_Count && !Log.m_aRuns[0].m_Finish && !std::strcmp(Log.m_aRuns[0].m_aMap, pMap))
				Log.m_aRuns[0].m_Finish = Time;
			else
			{
				CAttempt A{};
				std::memcpy(A.m_aMap, pMap, std::min(std::strlen(pMap), sizeof(A.m_aMap) - 1));
				A.m_Elapsed = A.m_Freezes = A.m_FrozenMs = A.m_Restarts = -1;
				A.m_Finish = Time;
				Log.Push(A);
			}
			m_LastFinish = Time;
			m_Restarts = 0;
			m_Awaiting = m_Retry = false;
			return true;
		}
	};
	inline uint32_t Check(uint32_t Value, const void *pBytes, size_t Size)
	{
		const auto *p = static_cast<const unsigned char *>(pBytes);
		while(Size--)
			Value = (Value ^ *p++) * 16777619u;
		return Value;
	}

	struct CVote
	{
		std::string_view m_Name;
		int m_Stars = -1;
	};
	inline CVote MapVote(std::string_view Desc, std::string_view Reason)
	{
		CVote Result{};
		if(Desc.substr(0, 5) == "Map: ")
			Desc.remove_prefix(5);
		else if(Desc.substr(0, 12) == "Change map: ")
			Desc.remove_prefix(12);
		else if(Reason != "/map")
			return {};
		const auto Pos = Desc.rfind(" [");
		if(Pos != Desc.npos && Desc.back() == ']')
		{
			auto Stars = Desc.substr(Pos + 2, Desc.size() - Pos - 3);
			int N = 0;
			while(Stars.substr(0, 3) == "★" && N < 10)
			{
				Stars.remove_prefix(3);
				++N;
			}
			if(N && Stars.empty())
			{
				Result.m_Stars = N;
				Desc = Desc.substr(0, Pos);
			}
		}
		if(Desc.empty() || Desc.size() >= 128 || Desc.find_first_of("\r\n;") != Desc.npos)
			return {};
		Result.m_Name = Desc;
		return Result;
	}
}
#endif
