#ifndef GAME_CLIENT_COMPONENTS_ERO_PROGRESS_H
#define GAME_CLIENT_COMPONENTS_ERO_PROGRESS_H
#include <algorithm>
#include <array>
#include <cmath>

// Session-local observations only. Never infer a route from straight-line distance.
struct CEroProgress
{
	struct CPoint
	{
		float m_X, m_Y;
		int m_Checkpoint;
	};
	std::array<CPoint, 2048> m_Run{}, m_Reference{};
	int m_Size = 0, m_Length = 0, m_Start = -1, m_Id = -1, m_Last = -1;
	int m_Checkpoint = -1, m_Value = -1, m_Finished = -1;
	int m_Scanned = 0;
	unsigned m_Mask = 0;
	bool m_Complete = false;

	void Interrupt()
	{
		m_Size = 0;
		m_Start = m_Checkpoint = m_Last = m_Value = m_Finished = m_Id = -1;
		m_Complete = false;
	}
	void Finish(int Id, int Tick)
	{
		if(Id != m_Id || m_Start < 0 || m_Finished >= 0)
			return;
		if(m_Complete && m_Size >= 5)
		{
			std::copy_n(m_Run.begin(), m_Size, m_Reference.begin());
			m_Length = m_Size;
		}
		m_Finished = Tick;
		m_Value = 100;
	}
	void Observe(int Id, int Start, int Tick, int Hz, float X, float Y, int Checkpoint, bool Scanned)
	{
		if(Id != m_Id || Start != m_Start || Tick < m_Last)
		{
			Interrupt();
			m_Id = Id;
			m_Start = Start;
			m_Complete = Tick - Start <= Hz;
		}
		if(m_Finished >= 0)
			return;
		if(m_Last >= 0 && Tick - m_Last > Hz * 2)
			m_Complete = false;
		const bool NewCp = Checkpoint > m_Checkpoint;
		if(!NewCp && m_Last >= 0 && Tick - m_Last < Hz / 5)
			return;
		m_Last = Tick;
		m_Checkpoint = std::max(m_Checkpoint, Checkpoint);
		if(!m_Size || NewCp || std::hypot(X - m_Run[m_Size - 1].m_X, Y - m_Run[m_Size - 1].m_Y) >= 48)
		{
			if(m_Size < (int)m_Run.size())
				m_Run[m_Size++] = {X, Y, m_Checkpoint};
			else
				m_Complete = false;
		}
		m_Value = Tick == Start ? 0 : -1;
		int First = -1, Best = -1;
		float Distance = 64 * 64;
		for(int i = 0; i < m_Length; ++i)
		{
			const auto &P = m_Reference[i];
			if(P.m_Checkpoint != m_Checkpoint)
				continue;
			const float Dx = X - P.m_X, Dy = Y - P.m_Y, D = Dx * Dx + Dy * Dy;
			if(D > 64 * 64)
				continue;
			if(First < 0)
				First = i;
			if(i - First > std::max(4, m_Length / 10))
				return; // crossing or repeated segment
			if(D <= Distance)
			{
				Best = i;
				Distance = D;
			}
		}
		if(Best >= 0)
			m_Value = 100 * Best / m_Length;
		else if(Scanned && m_Checkpoint >= 0)
		{
			int Passed = 0, Total = 0;
			for(int i = 0; i < 25; ++i)
				if(m_Mask & (1u << i))
				{
					++Total;
					Passed += i <= m_Checkpoint;
				}
			if(Passed)
				m_Value = 100 * Passed / (Total + 1);
		}
	}
};
#endif
