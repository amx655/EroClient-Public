#ifndef GAME_CLIENT_COMPONENTS_ERO_MARKET_H
#define GAME_CLIENT_COMPONENTS_ERO_MARKET_H
class CGameClient;
class CUIRect;
class IHttp;
void EroStudioOpen(CGameClient *pGame);
void EroMarketRender(CGameClient *pGame, IHttp *pHttp, CUIRect View);
bool EroMarketHasBackdrop();
void EroMarketBackdrop(CGameClient *pGame, CUIRect Area);
void EroRecentServer(CGameClient *pGame, CUIRect Area);
void EroMarketTick(CGameClient *pGame);
void EroMarketShutdown(CGameClient *pGame);
#endif
