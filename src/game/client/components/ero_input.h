#ifndef GAME_CLIENT_COMPONENTS_ERO_INPUT_H
#define GAME_CLIENT_COMPONENTS_ERO_INPUT_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace EroInput
{
	enum EMode { CLASSIC, FAST, SMOOTH, ADAPTIVE, CUSTOM };
	enum ESnap { OFF, LAST_INPUT, NEUTRAL };
	struct COptions
	{
		int m_Snap = OFF;
		int m_Delay = 0;
		int m_Subtick = 0;
		int m_Debounce = 0;
		int m_CustomMs = 20;

		void Set(int Snap, int Delay, int Subtick, int Debounce = 0, int CustomMs = 20)
		{
			m_Snap = Snap == LAST_INPUT || Snap == NEUTRAL ? Snap : OFF;
			m_Delay = std::clamp(Delay, 0, 200);
			m_Subtick = Subtick == 1;
			m_Debounce = Debounce == 1;
			m_CustomMs = std::clamp(CustomMs, 0, 150);
		}
	};
	inline COptions g_Options;

	enum EAction { HOOK, JUMP, ATTACK, LEFT, RIGHT, COUNT };

	constexpr EAction Action(std::string_view Bind)
	{
		return Bind == "+hook" ? HOOK : Bind == "+jump" ? JUMP : Bind == "+fire" ? ATTACK :
			Bind == "+left" ? LEFT : Bind == "+right" ? RIGHT : COUNT;
	}

	inline int OffsetMs(int Mode, bool Enabled, int LegacyMs, int PredictionMs, int CustomMs)
	{
		if(!Enabled)
			return 0;
		switch(Mode)
		{
		case FAST: return 20;
		case SMOOTH: return 5;
		case ADAPTIVE: return std::clamp(PredictionMs / 4, 12, 20);
		case CUSTOM: return std::clamp(CustomMs, 0, 150);
		default: return LegacyMs;
		}
	}

	struct CAdaptive
	{
		int m_Tick = -1, m_Ms = 0;
		bool Due(int Tick) const { return m_Tick < 0 || Tick < m_Tick || Tick - m_Tick >= 5; }

		int Update(int Tick, int Base, int ReceiveAge, int Jitter)
		{
			if(!Due(Tick))
				return m_Ms;
			const int Penalty = (ReceiveAge >= 100 ? 4 : 0) + std::clamp(Jitter / 5, 0, 4);
			const int Target = std::max(8, Base - Penalty);
			if(m_Tick < 0 || Tick < m_Tick)
				m_Ms = Target;
			else
				m_Ms += std::clamp(Target - m_Ms, -1, 1);
			m_Tick = Tick;
			return m_Ms;
		}
	};

	struct COffset
	{
		int m_Ms = 0;
		int Ticks() const { return (m_Ms + 19) / 20; }
		void Apply(int &Tick, float &Intra) const
		{
			Tick += m_Ms / 20;
			Intra += (m_Ms % 20) / 20.f;
			if(Intra > 1.f)
			{
				++Tick;
				Intra -= 1.f;
			}
		}
	};

	template<size_t N>
	bool ExactPair(const int (&aTicks)[N], int Tick, int First, int Last)
	{
		return Tick > 0 && Tick - 1 >= First && Tick <= Last &&
			aTicks[(Tick - 1) % N] == Tick - 1 && aTicks[Tick % N] == Tick;
	}

	struct CPress
	{
		int64_t m_LastNs = -1;
		int m_Key = -1;
	};

	struct CState
	{
		COffset m_Offset{};
		CAdaptive m_Adaptive{};
		std::array<CPress, COUNT> m_Presses{};
		unsigned m_Accepted = 0, m_Filtered = 0;
		int64_t m_AimNs = -1;
		float m_X = 0, m_Y = 0;
		EAction m_Aim = COUNT;
		bool m_AimPending = false;
		int m_LastDirection = 0;
		int64_t m_MoveNs = 0;

		bool HasAim(bool HookHeld) const
		{
			return m_AimPending && (m_Aim != HOOK || HookHeld);
		}

		void ClearPending()
		{
			m_AimPending = false;
			m_LastDirection = 0;
			m_MoveNs = 0;
			m_Presses = {};
		}

		int Direction(bool Left, bool Right, const COptions &Options, int64_t Now) const
		{
			if(!Left || !Right)
				return int(Right) - int(Left);
			if(Options.m_Snap != LAST_INPUT || Now - m_MoveNs < Options.m_Delay * 1000000LL)
				return 0;
			return m_LastDirection;
		}

		// Only the bind table knows whether a release occurred.
		bool Accept(EAction Id, int Key, bool Held, int WindowMs, int64_t Now, float X, float Y)
		{
			if(Id == COUNT)
				return true;
			auto &Press = m_Presses[Id];
			if(Held)
			{
				if(Press.m_Key == Key && Now >= Press.m_LastNs && Now - Press.m_LastNs < WindowMs * 1000000LL)
				{
					++m_Filtered;
					return false;
				}
				return true;
			}
			Press = {Now, Key};
			++m_Accepted;
			if(Id == LEFT || Id == RIGHT)
			{
				m_LastDirection = Id == LEFT ? -1 : 1;
				m_MoveNs = Now;
			}
			// One aim vector per outgoing input. The latest manual edge wins.
			if(Id == HOOK || Id == ATTACK)
			{
				m_AimPending = g_Options.m_Subtick != 0;
				m_Aim = Id;
				m_AimNs = Now;
				m_X = X;
				m_Y = Y;
			}
			return true;
		}
	};

	// Offline observer. Never dispatch commands or write to gameplay state.
	struct CTester
	{
		bool m_Visible = false;
		CState m_State{};
		std::array<int, COUNT> m_Keys{};
		EAction m_Last = COUNT;
		bool m_Down = false;
		int64_t m_DispatchNs = 0;

		void Observe(EAction Id, int Key, bool Down, bool Up, int64_t Now)
		{
			if(Id == COUNT)
				return;
			if(Down && !m_Keys[Id])
			{
				m_Keys[Id] = Key;
				m_State.Accept(Id, Key, false, 0, Now, 0, 0);
				m_Last = Id;
				m_Down = true;
			}
			if(Up && m_Keys[Id] == Key)
			{
				m_Keys[Id] = 0;
				m_Last = Id;
				m_Down = false;
			}
		}
	};
	inline CTester g_Tester;

	inline std::array<CState, 2> g_aState{};
}
#endif
