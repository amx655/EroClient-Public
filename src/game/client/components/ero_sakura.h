#ifndef GAME_CLIENT_COMPONENTS_ERO_SAKURA_H
#define GAME_CLIENT_COMPONENTS_ERO_SAKURA_H
#include <base/color.h>

#include <engine/graphics.h>

#include <game/client/ui_rect.h>

#include <cmath>

namespace Sakura
{
	inline constexpr ColorRGBA BACK(16 / 255.f, 16 / 255.f, 22 / 255.f, 1);
	inline constexpr ColorRGBA PANEL(33 / 255.f, 27 / 255.f, 43 / 255.f, 1);
	inline constexpr ColorRGBA SECONDARY(25 / 255.f, 23 / 255.f, 32 / 255.f, 1);
	inline constexpr ColorRGBA PINK(229 / 255.f, 160 / 255.f, 202 / 255.f, 1);
	inline constexpr ColorRGBA VIOLET(174 / 255.f, 141 / 255.f, 232 / 255.f, 1);
	inline constexpr ColorRGBA INK(244 / 255.f, 241 / 255.f, 248 / 255.f, 1);
	inline constexpr ColorRGBA MUTED(167 / 255.f, 161 / 255.f, 179 / 255.f, 1);
	inline constexpr ColorRGBA GREEN(142 / 255.f, 213 / 255.f, 176 / 255.f, 1);

	inline void Blossom(vec2 Center, float Radius)
	{
		for(int I = 0; I < 5; ++I)
		{
			float A = I * (2 * pi / 5) - pi / 2;
			vec2 C = Center + vec2(std::cos(A), std::sin(A)) * Radius * .62f;
			CUIRect{C.x - Radius * .42f, C.y - Radius * .42f, Radius * .84f, Radius * .84f}.Draw(I % 2 ? PINK : VIOLET, IGraphics::CORNER_ALL, Radius * .42f);
		}
		CUIRect{Center.x - Radius * .20f, Center.y - Radius * .20f, Radius * .40f, Radius * .40f}.Draw(BACK, IGraphics::CORNER_ALL, Radius * .20f);
	}
}
#endif
