#ifndef GAME_CLIENT_COMPONENTS_ERO_CREDITS_H
#define GAME_CLIENT_COMPONENTS_ERO_CREDITS_H

namespace EroCredits
{
	struct CContributor
	{
		const char *m_pName;
		const char *m_pRole;
		const char *m_pDate;
		const char *m_pThanks;
		const char *m_pSkin;
		bool m_CustomColors;
		int m_Body;
		int m_Feet;
	};

	inline constexpr CContributor s_aContributors[] = {
		{"kuseqw", "Lead Developer", "EroClient",
			"Thank you for leading development and shaping EroClient.", "kitty_cammo", false, 0, 0},
		{"ASPO", "Founding Tester · #001", "December 2026",
			"EroClient’s first tester. Thank you for your support, feedback and contribution to the project.",
			"default", true, 0xEF6889, 0xE95557},
	};
}
#endif
