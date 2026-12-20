#ifndef GAME_CLIENT_COMPONENTS_ERO_TEAM_H
#define GAME_CLIENT_COMPONENTS_ERO_TEAM_H

#include <engine/shared/config.h>

#include <game/client/ui_rect.h>

class CGameClient;

namespace EroTeam
{
	inline char *Message(int I)
	{
		char *Messages[] = {g_Config.m_EroTeamMsg1, g_Config.m_EroTeamMsg2, g_Config.m_EroTeamMsg3, g_Config.m_EroTeamMsg4};
		return Messages[I];
	}
	inline constexpr const char *Commands[] = {"ero_team_send 1", "ero_team_send 2", "ero_team_send 3", "ero_team_send 4"};
	int Current(CGameClient *G);
	void Draw(CGameClient *G, CUIRect Area, bool Preview, const int *Layout = nullptr, CUIRect *Bounds = nullptr);
	void Feedback(CGameClient *G, int Sound);
}
#endif
