#ifndef GAME_CLIENT_COMPONENTS_ERO_OPTIMIZER_H
#define GAME_CLIENT_COMPONENTS_ERO_OPTIMIZER_H

#include <array>

namespace EroLab
{
	// Render cap, background rendering, menu detail, environment intensity.
	using TGraphics = std::array<int, 4>;
	inline constexpr TGraphics PROFILES[] = {
		{240, 0, 1, 25},
		{144, 0, 2, 55},
		{0, 1, 2, 100},
		{60, 0, 0, 0},
	};

	struct COptimizerBackup
	{
		int m_Profile = -1;
		TGraphics m_Before{};

		bool Valid() const
		{
			constexpr TGraphics Max = {10000, 1, 2, 100};
			for(int i = 0; i < 4; ++i)
				if(m_Before[i] < 0 || m_Before[i] > Max[i])
					return false;
			return m_Profile >= 0 && m_Profile < 4 && m_Before != PROFILES[m_Profile];
		}

		TGraphics Restore(TGraphics Current) const
		{
			if(Valid())
				for(int i = 0; i < 4; ++i)
					if(Current[i] == PROFILES[m_Profile][i])
						Current[i] = m_Before[i];
			return Current;
		}
	};
	inline COptimizerBackup Backup;
}
#endif
