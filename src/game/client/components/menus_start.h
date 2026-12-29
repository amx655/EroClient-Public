/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_MENUS_START_H
#define GAME_CLIENT_COMPONENTS_MENUS_START_H

#include "ero_home_layout.h"

#include <game/client/component.h>
#include <game/client/ui_rect.h>

class CMenusStart : public CComponentInterfaces
{
public:
	void EditHome(const char *pConfig)
	{
		m_Editing = true;
		m_Drag = -1;
		m_Draft = EroHome::Parse(pConfig);
	}
	void RenderStartMenu(CUIRect MainView, double Age = 1);

private:
	bool m_Editing = false, m_Snap = true, m_Right = false;
	int m_Drag = -1, m_Selected = 4;
	vec2 m_Grab{};
	EroHome::TLayout m_Saved{}, m_Draft{};
	std::string m_Cached;
	bool CheckHotKey(int Key) const;
};

#endif
