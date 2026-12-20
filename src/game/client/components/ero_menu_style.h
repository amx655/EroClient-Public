#ifndef GAME_CLIENT_COMPONENTS_ERO_MENU_STYLE_H
#define GAME_CLIENT_COMPONENTS_ERO_MENU_STYLE_H

#include <base/time.h>
#include <engine/graphics.h>
#include <game/client/ui_rect.h>

#include <cmath>

struct CEroMenuTheme
{
	const char *m_pName;
	float m_Hue;
	float m_SecondaryHue;
};

inline constexpr CEroMenuTheme ERO_MENU_THEMES[] = {
	{"Obsidian", 0.62f, 0.55f},
	{"Aurora", 0.46f, 0.76f},
	{"Ember", 0.04f, 0.12f},
	{"Orbit", 0.73f, 0.55f},
	{"Lotus", 0.91f, 0.80f},
	{"Glacier", 0.55f, 0.48f},
	{"Verdant", 0.33f, 0.18f},
};

inline void DrawEroMenuMotif(const CUIRect &Area, int Theme, ColorRGBA Accent, float Phase, vec2 Pointer, int Detail)
{
	if(Detail == 0)
		return;

	const ColorRGBA Secondary = color_cast<ColorRGBA>(ColorHSLA(ERO_MENU_THEMES[Theme].m_SecondaryHue, 0.66f, 0.66f));
	for(int Index = 0; Index < 12; ++Index)
	{
		const float T = (Index + 0.5f) / 12;
		const vec2 Center(Area.x + T * Area.w, Area.Center().y);
		const float Response = Detail == 2 ? std::max(0.f, 1.f - distance(Center, Pointer) / 85.f) : 0.f;
		const float Wave = std::sin(Index * 0.62f + Phase + 2 * Response);
		float Height = 4;
		float Offset = 0;
		switch(Theme)
		{
		case 0: Height = 6 + (Index % 4) * 3 + Response * 8; break;
		case 1: Height = 12 + Wave * 7; Offset = Wave * 4; break;
		case 2: Height = 3 + (Index % 3) * 2; Offset = Wave * 7 - Response * 5; break;
		case 3: Offset = std::cos(T * 6.28f + Phase) * (9 + Response * 4); break;
		case 4: Height = (1 - std::abs(T - 0.5f) * 2) * (14 + Response * 8) + 3; break;
		case 5: Height = 6 + (Index % 2) * 7; Offset = (Index % 2 ? 1 : -1) * (4 + Response * 5); break;
		case 6: Height = 7 + Wave * (3 + Response * 5); Offset = (T - 0.5f) * 12; break;
		}
		const float Width = std::min(5.f, Area.w / 17);
		const ColorRGBA Color = Index % 3 == 0 ? Secondary : Accent;
		CUIRect{Center.x - Width / 2, Center.y - Height / 2 + Offset, Width, Height}.Draw(Color.WithAlpha(0.55f + Response * 0.4f), IGraphics::CORNER_ALL, std::min(Width, Height) / 2);
	}
}

#endif
