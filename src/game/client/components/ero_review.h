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
