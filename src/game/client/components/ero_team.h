#ifndef GAME_CLIENT_COMPONENTS_ERO_TEAM_H
#define GAME_CLIENT_COMPONENTS_ERO_TEAM_H

#include <engine/shared/config.h>

#include <game/client/ui_rect.h>

class CGameClient;

namespace EroTeam
{
	int Current(CGameClient *G);
	void Draw(CGameClient *G, CUIRect Area, bool Preview, const int *Layout = nullptr, CUIRect *Bounds = nullptr);
	void Feedback(CGameClient *G, int Sound);
}
#endif
