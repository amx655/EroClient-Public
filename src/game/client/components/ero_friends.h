#pragma once
#include <game/client/ui_rect.h>
class CGameClient;
namespace EroFriends
{
	bool Browser(CGameClient *G, CUIRect &R, void (*Connect)(CGameClient *, const char *));
	void Init(CGameClient *G);
	void Update(CGameClient *G, bool Shutdown = false);
	void Draw(CGameClient *G, CUIRect R, void (*Connect)(CGameClient *, const char *));
	enum ENotice { INFO_NOTICE, SUCCESS_NOTICE, WARNING_NOTICE, ERROR_NOTICE };
	bool Notify(const char *pText, ENotice Type, const char *pDetail = "");
	void Toast(CGameClient *G);
	void Popup(CGameClient *G, const char *Name, const char *Clan, int PlayerId = -1);
	void Toggle(CGameClient *G, const char *Name, const char *Clan);
	void Extra(CGameClient *G, CUIRect R, const char *Name, const char *Clan);
	bool Indicators();
}
extern unsigned EroContactsRevision, EroServersRevision;
