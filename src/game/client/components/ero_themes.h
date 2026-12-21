#ifndef GAME_CLIENT_COMPONENTS_ERO_THEMES_H
#define GAME_CLIENT_COMPONENTS_ERO_THEMES_H
#include "ero_menu_style.h"

#include <base/str.h>

#include <engine/shared/config.h>

#include <cstdlib>

namespace EroThemes
{
	inline float NoticeOpacity(float Age, float Duration)
	{
		if(Age < 0 || Age >= Duration)
			return 0;
		if(!g_Config.m_EroTransitions)
			return 1;
		return std::clamp(std::min(Age, Duration - Age) / (g_Config.m_EroTransitions == 1 ? .12f : .18f), 0.f, 1.f);
	}

	inline ColorRGBA NoticePanel(float Fade)
	{
		return ColorRGBA(0x17171bu).WithAlpha(.84f * Fade);
	}

	struct Palette
	{
		const char *m_pName;
		ColorRGBA m_Back, m_Panel, m_Accent, m_Text;
	};
	inline constexpr Palette Extra[] = {
		{"Midnight", ColorRGBA(0x090B10u), ColorRGBA(0x171B24u), ColorRGBA(0x596477u), ColorRGBA(0xDDE3EEu)},
		{"Crimson", ColorRGBA(0x160D14u), ColorRGBA(0x32151Fu), ColorRGBA(0xB64766u), ColorRGBA(0xF3D5DEu)},
		{"Abyss", ColorRGBA(0x07141Cu), ColorRGBA(0x102A39u), ColorRGBA(0x24A8BAu), ColorRGBA(0xD1F3F4u)},
		{"Neon", ColorRGBA(0x100A1Cu), ColorRGBA(0x241334u), ColorRGBA(0xA14DFFu), ColorRGBA(0xEACFFFu)},
		{"Sakura", ColorRGBA(0x1B121Bu), ColorRGBA(0x392333u), ColorRGBA(0xDE8CACu), ColorRGBA(0xFFE4EDu)},
		{"Royal", ColorRGBA(0x12110Eu), ColorRGBA(0x29251Bu), ColorRGBA(0xD5AE58u), ColorRGBA(0xF6E8C8u)},
		{"Emerald", ColorRGBA(0x0C1715u), ColorRGBA(0x18332Du), ColorRGBA(0x4DBB92u), ColorRGBA(0xD8F4E7u)},
		{"Sunset", ColorRGBA(0x20121Eu), ColorRGBA(0x44273Au), ColorRGBA(0xF18D68u), ColorRGBA(0xFFE0C8u)},
	};
	inline char *Slot(int I)
	{
		char *apSlots[] = {g_Config.m_EroPalette0, g_Config.m_EroPalette1, g_Config.m_EroPalette2, g_Config.m_EroPalette3, g_Config.m_EroPalette4, g_Config.m_EroPalette5, g_Config.m_EroPalette6, g_Config.m_EroPalette7};
		return apSlots[I - 15];
	}
	inline Palette Get(int I)
	{
		if(I < 7)
		{
			const auto &T = ERO_MENU_THEMES[I];
			auto H = [&](float S, float L) { return color_cast<ColorRGBA>(ColorHSLA(T.m_Hue, S, L)); };
			return {T.m_pName, H(.22f, .065f), H(.24f, .10f), H(.55f, .66f), ColorRGBA(1, 1, 1)};
		}
		if(I < 15)
			return Extra[I - 7];
		const char *p = Slot(I);
		if(str_length(p) <= 25 || p[24] != ':' || !str_utf8_check(p + 25) || str_length(p + 25) > 48)
			return {};
		size_t Size, Count;
		str_utf8_stats(p + 25, 49, 12, &Size, &Count);
		if(Size != size_t(str_length(p + 25)))
			return {};
		unsigned a[4] = {};
		for(int j = 0; j < 24; ++j)
		{
			int D = p[j] >= '0' && p[j] <= '9' ? p[j] - '0' : p[j] >= 'a' && p[j] <= 'f' ? p[j] - 'a' + 10 :
												       -1;
			if(D < 0)
				return {};
			a[j / 6] = a[j / 6] * 16 + D;
		}
		return {p + 25, ColorRGBA(a[0]), ColorRGBA(a[1]), ColorRGBA(a[2]), ColorRGBA(a[3])};
	}
	inline unsigned Accent(int I, Palette P)
	{
		if(I < 7)
			return ColorHSLA(ERO_MENU_THEMES[I].m_Hue, .62f, .56f, .89f).Pack(true);
		return color_cast<ColorHSLA>(P.m_Accent.WithAlpha(.89f)).Pack(true);
	}
	inline void Select(int I)
	{
		auto P = Get(I);
		if(!P.m_pName)
			return;
		g_Config.m_TcMenuTheme = I;
		g_Config.m_UiColor = Accent(I, P);
	}
	inline ColorRGBA Blend(ColorRGBA A, ColorRGBA B, float T)
	{
		for(int i = 0; i < 4; i++)
			A[i] += (B[i] - A[i]) * T;
		return A;
	}
	inline ColorRGBA Readable(ColorRGBA Text, ColorRGBA Surface)
	{
		auto Light = [](ColorRGBA C) { return .2126f * C.r + .7152f * C.g + .0722f * C.b; };
		float L = Light(Surface);
		if(std::abs(Light(Text) - L) < .42f)
			return L > .5f ? ColorRGBA(0, 0, 0) : ColorRGBA(1, 1, 1);
		return Text;
	}
	inline Palette Current()
	{
		int I = g_Config.m_TcMenuTheme;
		auto P = Get(I);
		if(!P.m_pName)
		{
			Select(0);
			return Get(0);
		}
		ColorHSLA H(g_Config.m_UiColor, true);
		if(I < 7)
		{
			P.m_Back = color_cast<ColorRGBA>(ColorHSLA(H.h, .22f, .065f));
			P.m_Panel = color_cast<ColorRGBA>(ColorHSLA(H.h, .24f, .10f));
			P.m_Accent = color_cast<ColorRGBA>(ColorHSLA(H.h, .55f, .66f));
		}
		else if(g_Config.m_UiColor != Accent(I, P))
			P.m_Accent = color_cast<ColorRGBA>(H).WithAlpha(1);
		return P;
	}
	inline Palette Transition(Palette Target, double Now)
	{
		static Palette From = Target, Last = Target;
		static double Start = Now;
		static int Id = g_Config.m_TcMenuTheme;
		if(Id != g_Config.m_TcMenuTheme)
		{
			Id = g_Config.m_TcMenuTheme;
			From = Last;
			Start = Now;
		}
		float T = g_Config.m_EroTransitions ? std::clamp(float((Now - Start) / (g_Config.m_EroTransitions == 1 ? .20 : .25)), 0.f, 1.f) : 1;
		T = T * T * (3 - 2 * T);
		Last = {Target.m_pName, Blend(From.m_Back, Target.m_Back, T), Blend(From.m_Panel, Target.m_Panel, T), Blend(From.m_Accent, Target.m_Accent, T), Blend(From.m_Text, Target.m_Text, T)};
		return Last;
	}
}
#endif
