#ifndef GAME_CLIENT_COMPONENTS_ERO_CHAT_LAYOUT_H
#define GAME_CLIENT_COMPONENTS_ERO_CHAT_LAYOUT_H

#include <engine/shared/config.h>

#include <game/client/ui_rect.h>

#include <algorithm>

namespace EroChat
{
	struct CAppearance
	{
		bool operator==(const CAppearance &) const = default;
		int m_Width = 340;
		int m_Height = 180;
		int m_Anchor = 2;
		int m_Panel = 55;
		int m_Radius = 6;
		int m_Input = 91;
		int m_Gap = 0;
		int m_Nick = 0;
		int m_Body = 0;
		int m_Mention = 0;
		int m_Outline = 1;
		int m_Stroke = 0;
		int m_Limit = 64;
		int m_Hold = 14;
		int m_Fade = 20;

		void Load()
		{
			m_Width = g_Config.m_EroChatWidth;
			m_Height = g_Config.m_EroChatHeight;
			m_Anchor = g_Config.m_EroChatAnchor;
			m_Panel = g_Config.m_EroChatPanel;
			m_Radius = g_Config.m_EroChatRadius;
			m_Input = g_Config.m_EroChatInput;
			m_Gap = g_Config.m_EroChatGap;
			m_Nick = g_Config.m_EroChatNick;
			m_Body = g_Config.m_EroChatBody;
			m_Mention = g_Config.m_EroChatMention;
			m_Outline = g_Config.m_EroChatOutline;
			m_Stroke = g_Config.m_EroChatStroke;
			m_Limit = g_Config.m_EroChatLimit;
			m_Hold = g_Config.m_EroChatHold;
			m_Fade = g_Config.m_EroChatFade;
		}
		void Save() const
		{
			g_Config.m_EroChatWidth = m_Width;
			g_Config.m_EroChatHeight = m_Height;
			g_Config.m_EroChatAnchor = m_Anchor;
			g_Config.m_EroChatPanel = m_Panel;
			g_Config.m_EroChatRadius = m_Radius;
			g_Config.m_EroChatInput = m_Input;
			g_Config.m_EroChatGap = m_Gap;
			g_Config.m_EroChatNick = m_Nick;
			g_Config.m_EroChatBody = m_Body;
			g_Config.m_EroChatMention = m_Mention;
			g_Config.m_EroChatOutline = m_Outline;
			g_Config.m_EroChatStroke = m_Stroke;
			g_Config.m_EroChatLimit = m_Limit;
			g_Config.m_EroChatHold = m_Hold;
			g_Config.m_EroChatFade = m_Fade;
		}
	};
	inline CAppearance Preview;
	inline bool Advanced = false;

	inline float Fade(float Age, int Seconds, int Tenths)
	{
		return std::clamp(1.f - (Age - Seconds) * 10.f / Tenths, 0.f, 1.f);
	}

	template<typename F>
	inline void Stroke(int Thickness, float Unit, F Draw)
	{
		if(Thickness > 1)
		{
			const float D = (Thickness - 1) * Unit;
			Draw(-D, 0);
			Draw(D, 0);
			Draw(0, -D);
			Draw(0, D);
		}
	}

	inline CUIRect SafeArea(CUIRect Screen)
	{
		Screen.Margin(8, &Screen);
		return Screen;
	}

	inline CUIRect Place(CUIRect Safe, int PosX = g_Config.m_EroChatX, int PosY = g_Config.m_EroChatY, int Width = g_Config.m_EroChatWidth, int Height = g_Config.m_EroChatHeight, int Anchor = g_Config.m_EroChatAnchor)
	{
		const float W = std::min(float(Width), Safe.w);
		const float H = std::min(float(Height), Safe.h);
		float X = std::clamp(float(PosX), 0.f, Safe.w - W);
		float Y = std::clamp(float(PosY), 0.f, Safe.h - H);
		if(Anchor & 1)
			X = Safe.w - W - X;
		if(Anchor & 2)
			Y = Safe.h - H - Y;
		return {Safe.x + X, Safe.y + Y, W, H};
	}
}

#endif
