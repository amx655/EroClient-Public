#ifndef GAME_CLIENT_COMPONENTS_ERO_FREEZE_H
#define GAME_CLIENT_COMPONENTS_ERO_FREEZE_H
#include <engine/graphics.h>
#include <engine/shared/config.h>

inline void DrawEroFreeze(IGraphics *Gr, vec2 Pos, float Size, float Alpha, int Group = 0)
{
	const int Mode = g_Config.m_EroIce;
	if(!Mode || !g_Config.m_EroIcePower || !g_Config.m_EroIceFxAlpha || Alpha <= 0)
		return;
	const float Power = g_Config.m_EroIcePower / 100.f;
	const int Hue = Group == 1 ? g_Config.m_EroIceTeamHue : Group == 2 ? g_Config.m_EroIceOtherHue : -1;
	const auto Color = color_cast<ColorRGBA>(ColorHSLA((Hue < 0 ? g_Config.m_EroIceHue : Hue) / 360.f, .85f, .72f));
	const int Count = Mode == 3 ? 36 : 4 + int(Power * 8);
	Gr->TextureClear();
	Gr->QuadsBegin();
	for(int i = 0; i < Count; ++i)
	{
		const float A = 2.f * pi * i / Count;
		const vec2 Dir(std::cos(A), std::sin(A));
		const vec2 P = Pos + Dir * Size * (.355f + (Mode == 2 ? .055f : 0.f));
		Gr->QuadsSetRotation(A + (Mode == 2 ? pi * .25f : 0.f));
		const int Layers = Mode == 3 ? 4 : 1;
		for(int j = Layers; j > 0; --j)
		{
			Gr->SetColor(Color.WithAlpha(Alpha * g_Config.m_EroIceFxAlpha * .01f * Power * (Mode == 3 ? .16f : .88f)));
			const float W = Mode == 3 ? .05f*j : Mode == 2 ? .086f : .035f;
			IGraphics::CQuadItem Q(P.x, P.y, Size * W, Size * (Mode == 1 ? .095f : Mode == 2 ? W : .08f));
			Gr->QuadsDraw(&Q, 1);
		}
	}
	Gr->QuadsSetRotation(0);
	Gr->QuadsEnd();
}
#endif
