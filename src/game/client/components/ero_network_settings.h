#ifndef GAME_CLIENT_COMPONENTS_ERO_NETWORK_SETTINGS_H
#define GAME_CLIENT_COMPONENTS_ERO_NETWORK_SETTINGS_H

#include <engine/shared/config.h>
#include <engine/shared/ero_antiping.h>
#include <engine/shared/ero_network.h>

namespace EroNetwork
{
	inline CSettings Current()
	{
		return {EroAntiPing::g_Profile, int(EroAntiPing::g_Margin.m_Enabled), g_Config.m_ClPredictionMargin,
			g_Config.m_ClAntiPing, g_Config.m_ClAntiPingPlayers};
	}

	inline const char *Advice()
	{
		if(g_Live.m_Last < 0)
			return "Connect to a server to collect samples.";
		const auto &Sample = g_Live.m_aHistory[(g_Live.m_Next + 299) % 300];
		if(Sample.m_Age >= 150)
			return "Long receive gap. Check Diagnostics+ for a simultaneous frame spike.";
		if(g_Live.m_Jitter >= 15)
			return "Ping changed sharply. Compare several runs on the same server.";
		return "Compare runs on the same server. Lower packet age alone proves no speedup.";
	}
}

#endif
