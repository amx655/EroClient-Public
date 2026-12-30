#ifndef GAME_CLIENT_COMPONENTS_ERO_PROGRESS_H
#define GAME_CLIENT_COMPONENTS_ERO_PROGRESS_H

// Only display endpoints observed in server events. A route cannot be inferred from tiles.
struct CEroProgress
{
	int m_Start = -1, m_Id = -1, m_Value = -1, m_Finished = -1;
	void Interrupt() { *this = {}; }
	void Finish(int Id, int Tick)
	{
		if(Id != m_Id || m_Start < 0 || m_Finished >= 0)
			return;
		m_Finished = Tick;
		m_Value = 100;
	}
	void Observe(int Id, int Start, int Tick)
	{
		if(Id != m_Id || Start != m_Start)
			Interrupt();
		m_Id = Id;
		m_Start = Start;
		if(m_Finished < 0)
			m_Value = Tick == Start ? 0 : -1;
	}
};
#endif
