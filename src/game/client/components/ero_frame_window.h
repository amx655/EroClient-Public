#ifndef GAME_CLIENT_COMPONENTS_ERO_FRAME_WINDOW_H
#define GAME_CLIENT_COMPONENTS_ERO_FRAME_WINDOW_H
#include <algorithm>
#include <cmath>
#include <functional>

// Consecutive frame intervals in ms. The oldest included frame ends within
// the last minute. Fixed capacity covers sustained rates up to 4369 FPS.
class CEroFrameWindow
{
	static constexpr int CAPACITY = 1 << 18;
	float m_Frames[CAPACITY];
	double m_Total = 0;
	int m_First = 0, m_Count = 0, m_Spikes = 0, m_Threshold = 0;
	// Two-level histogram, one microsecond per bin. Long frames go into a
	// separate FIFO. At most 917 intervals >=65.536 ms can end in one minute.
	struct CBlock
	{
		int m_Count;
		double m_Sum;
	};
	CBlock m_Blocks[256] = {};
	int m_Bins[65536] = {};
	float m_Long[1024], m_Work[1024];
	int m_Head = 0, m_Size = 0;
	double m_LongSum = 0;
	int Index(int I) const { return (m_First + I) & (CAPACITY - 1); }
	void Track(float Ms, int Delta)
	{
		if(Ms >= 65.536f)
		{
			if(Delta > 0)
				m_Long[(m_Head + m_Size) % 1024] = Ms;
			else
				m_Head = (m_Head + 1) % 1024;
			m_Size += Delta;
			m_LongSum = m_Size ? m_LongSum + Delta * double(Ms) : 0;
			return;
		}
		int Us = std::clamp(int(Ms * 1000 + .5f), 1, 65535);
		m_Bins[Us] += Delta;
		CBlock &B = m_Blocks[Us / 256];
		B.m_Count += Delta;
		B.m_Sum += Delta * Us;
	}
	void Pop()
	{
		float F = m_Frames[m_First];
		Track(F, -1);
		m_Total -= F;
		m_Spikes -= F > m_Threshold;
		m_First = Index(1);
		--m_Count;
	}

public:
	void Clear()
	{
		if(m_Count)
		{
			std::fill_n(m_Bins, 65536, 0);
			std::fill_n(m_Blocks, 256, CBlock{});
		}
		m_Total = m_LongSum = 0;
		m_Head = m_Size = m_First = m_Count = m_Spikes = m_Threshold = 0;
	}
	void Push(float Ms, int Threshold)
	{
		if(!(Ms > 0) || !std::isfinite(Ms))
			return;
		if(Ms >= 60000)
			Clear();
		if(Threshold != m_Threshold)
		{
			m_Threshold = Threshold;
			m_Spikes = 0;
			for(int i = 0; i < m_Count; ++i)
				m_Spikes += m_Frames[Index(i)] > Threshold;
		}
		if(m_Count == CAPACITY)
			Pop();
		m_Frames[Index(m_Count++)] = Ms;
		m_Total += Ms;
		m_Spikes += Ms > Threshold;
		Track(Ms, 1);
		while(m_Count > 1 && m_Total - m_Frames[m_First] >= 60000.)
			Pop();
	}
	int Count() const { return m_Count; }
	int Spikes() const { return m_Spikes; }
	float Average() const { return m_Count ? float(m_Total / m_Count) : 0; }
	float Low()
	{
		if(!m_Count)
			return 0;
		const int K = (m_Count + 99) / 100;
		if(m_Size > K)
		{
			for(int i = 0; i < m_Size; ++i)
				m_Work[i] = m_Long[(m_Head + i) % 1024];
			std::nth_element(m_Work, m_Work + K - 1, m_Work + m_Size, std::greater<float>());
			double Sum = 0;
			for(int i = 0; i < K; i++)
				Sum += m_Work[i];
			return float(1000. * K / Sum);
		}
		double Us = m_LongSum * 1000;
		int Left = K - m_Size;
		for(int i = 255; i >= 0 && Left; --i)
		{
			const auto &B = m_Blocks[i];
			if(B.m_Count <= Left)
			{
				Left -= B.m_Count;
				Us += B.m_Sum;
				continue;
			}
			for(int j = i * 256 + 255; j >= i * 256 && Left; --j)
			{
				int Take = std::min(Left, m_Bins[j]);
				Us += double(Take) * j;
				Left -= Take;
			}
		}
		return float(1000000. * K / Us);
	}
};
#endif
