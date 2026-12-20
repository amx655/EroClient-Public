#ifndef GAME_CLIENT_COMPONENTS_ERO_CHAT_LAYOUT_H
#define GAME_CLIENT_COMPONENTS_ERO_CHAT_LAYOUT_H

#include <engine/shared/config.h>

#include <game/client/ui_rect.h>

#include <algorithm>

namespace EroChat
{
	inline CUIRect SafeArea(CUIRect Screen)
	{
		Screen.Margin(8, &Screen);
		return Screen;
	}

	inline CUIRect Place(CUIRect Safe)
	{
		const float W = std::min(float(g_Config.m_EroChatWidth), Safe.w);
		const float H = std::min(float(g_Config.m_EroChatHeight), Safe.h);
		float X = std::clamp(float(g_Config.m_EroChatX), 0.f, Safe.w - W);
		float Y = std::clamp(float(g_Config.m_EroChatY), 0.f, Safe.h - H);
		if(g_Config.m_EroChatAnchor & 1)
			X = Safe.w - W - X;
		if(g_Config.m_EroChatAnchor & 2)
			Y = Safe.h - H - Y;
		return {Safe.x + X, Safe.y + Y, W, H};
	}
}

#endif
