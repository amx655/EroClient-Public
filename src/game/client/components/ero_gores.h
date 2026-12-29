#ifndef GAME_CLIENT_COMPONENTS_ERO_GORES_H
#define GAME_CLIENT_COMPONENTS_ERO_GORES_H

#include <chrono>
#include <string_view>

class CEroGoresWheel
{
	std::chrono::nanoseconds m_Ready{};

public:
	static constexpr bool CycleBind(std::string_view Bind)
	{
		return Bind == "+nextweapon" || Bind == "+prevweapon";
	}

	// Direct weapon slots are one-based. A suppressed step extends the
	// quiet interval but never schedules a delayed switch.
	int Select(std::chrono::nanoseconds Now, int Wanted, int Current)
	{
		const bool Ready = Now >= m_Ready;
		m_Ready = Now + std::chrono::milliseconds(90);
		if(!Ready)
			return 0;
		const int Slot = Wanted == 1 || Wanted == 2 ? Wanted : Current;
		return Slot == 1 ? 2 : 1;
	}
};

// One physical press can produce one complete fire edge pair. Weapon slots
// use the same one-based convention as +weapon1 and +weapon2.
namespace EroGores
{
	inline int ClickEnabled = 0;

	class CClick
	{
		enum EPhase { START, IDLE, SELECT, STRIKE, RELATIVE_STRIKE, RETURN };
		EPhase m_Phase = START;
		int m_AttackTick = 0;
		int m_SelectTick = -1;
		std::chrono::nanoseconds m_Deadline{};

		int m_Taps = 0;
		std::chrono::nanoseconds m_LastTap{};
		bool m_ManualGun = false;

	public:
		void SelectWeapon()
		{
			Cancel();
			m_Taps = 0;
			m_ManualGun = false;
		}
		// True consumes the press. False leaves it to the normal +fire press/release path.
		bool HandlePress(std::chrono::nanoseconds Now, int Mode, int Weapon, int &Wanted)
		{
			if(Mode == 0)
			{
				m_ManualGun = false;
				m_Taps = 0;
			}
			if(m_ManualGun)
				return Weapon != 2;
			if(Mode > 0)
			{
				if(m_Taps == 0 || Now < m_LastTap || Now - m_LastTap > std::chrono::milliseconds(280))
				{
					m_Taps = 1;
				}
				else
				{
					++m_Taps;
					if(m_Taps >= Mode + 1)
					{
						Cancel();
						m_Taps = 0;
						m_ManualGun = true;
						m_Deadline = Now + std::chrono::milliseconds(750);
						Wanted = 2;
					}
					m_LastTap = Now;
					return true;
				}
				m_LastTap = Now;
			}
			Press(Now, Wanted);
			return true;
		}
		void Cancel() { m_Phase = IDLE; }
		bool Pending() const { return m_Phase == SELECT || m_Phase == STRIKE || m_Phase == RELATIVE_STRIKE; }

		void Press(std::chrono::nanoseconds Now, int &Wanted)
		{
			if(m_Phase != START && m_Phase != IDLE)
				return;
			Wanted = 1;
			m_Phase = SELECT;
			m_SelectTick = -1;
			m_Deadline = Now + std::chrono::milliseconds(750);
		}

		// Require a separate selection tick before using local weapon prediction. Never
		// issue a second fire edge if a shot is denied or an ack is lost.
		void Update(std::chrono::nanoseconds Now, int Weapon, int AttackTick, int &Wanted, int &Fire, int Mask, int Tick = -1, bool PredictedHammer = false, int *pPrevWeapon = nullptr)
		{
			if(m_ManualGun)
			{
				if(Weapon == 2)
					m_Deadline = Now + std::chrono::milliseconds(750);
				else if(Now >= m_Deadline)
					SelectWeapon();
				return;
			}
			if(Fire & 1)
			{
				Cancel();
				return;
			}
			if(m_Phase == START)
			{
				Wanted = 2;
				m_Phase = IDLE;
			}
			if(Pending() && Wanted != (m_Phase == RELATIVE_STRIKE ? 0 : 1))
				Cancel();
			// DDNet reads relative selection from this input before firing.
			// Direct selection would override it using the previous tick.
			const bool Relative = m_Phase == SELECT && m_SelectTick < 0 && Weapon == 2 &&
				pPrevWeapon && !(*pPrevWeapon & 1);
			if(m_Phase == SELECT && m_SelectTick < 0)
				m_SelectTick = Tick;
			const bool Switched = Weapon == 2 && PredictedHammer && m_SelectTick >= 0 && Tick > m_SelectTick;
			if(m_Phase == SELECT && Now < m_Deadline && (Weapon == 1 || Switched || Relative))
			{
				if(Relative)
				{
					*pPrevWeapon = (*pPrevWeapon + 2) & Mask;
					Wanted = 0;
				}
				Fire = (Fire + 2) & Mask;
				m_AttackTick = AttackTick;
				m_Phase = Relative ? RELATIVE_STRIKE : STRIKE;
				m_Deadline = Now + std::chrono::milliseconds(750);
			}
			if(Pending() && (Now >= m_Deadline || (m_Phase != SELECT && AttackTick != m_AttackTick)))
			{
				Wanted = 2;
				m_Phase = RETURN;
				m_Deadline = Now + std::chrono::milliseconds(750);
			}
			if(m_Phase == RETURN && (Weapon == 2 || Wanted != 2 || Now >= m_Deadline))
				Cancel();
		}
	};
	inline CClick Click;
}

#endif
