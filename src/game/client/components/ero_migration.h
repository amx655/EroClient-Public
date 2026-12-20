#ifndef GAME_CLIENT_COMPONENTS_ERO_MIGRATION_H
#define GAME_CLIENT_COMPONENTS_ERO_MIGRATION_H

class CGameClient;
class CUIRect;

namespace EroMigration
{
	// Returns true when the first-run wizard may continue.
	bool Draw(CGameClient *pGame, CUIRect Area, bool First);
}
#endif
