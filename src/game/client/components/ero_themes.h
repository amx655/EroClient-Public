#ifndef GAME_CLIENT_COMPONENTS_ERO_THEMES_H
#define GAME_CLIENT_COMPONENTS_ERO_THEMES_H
#include "ero_menu_style.h"
#include "ero_motion.h"

#include <base/str.h>
#include <base/time.h>

#include <engine/shared/config.h>

#include <cstdlib>

namespace EroMotion
{
	inline double Now() { return double(time_get()) / time_freq(); }
	inline float Duration(float Base) { return Seconds(g_Config.m_EroTransitions, Base, g_Config.m_EroMotionSpeed); }
	inline float Enter(double Age, float Base, int Index = 0, bool Bounce = false)
	{
		return Reveal(Age, Base, g_Config.m_EroTransitions, g_Config.m_EroMotionSpeed, Index, Bounce);
	}
}

namespace EroThemes
{
	inline float NoticeOpacity(float Age, float Duration)
	{
		if(Age < 0 || Age >= Duration)
			return 0;
		if(!g_Config.m_EroTransitions)
			return 1;
		return std::min(EroMotion::Enter(Age, .22f), EroMotion::Enter(Duration - Age, .12f));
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
		{"Sakura", ColorRGBA(0x15151Bu), ColorRGBA(0x272433u), ColorRGBA(0xDE8CACu), ColorRGBA(0xFFE4EDu)},
		{"Royal", ColorRGBA(0x12110Eu), ColorRGBA(0x29251Bu), ColorRGBA(0xD5AE58u), ColorRGBA(0xF6E8C8u)},
		{"Emerald", ColorRGBA(0x0C1715u), ColorRGBA(0x18332Du), ColorRGBA(0x4DBB92u), ColorRGBA(0xD8F4E7u)},
		{"Sunset", ColorRGBA(0x20121Eu), ColorRGBA(0x44273Au), ColorRGBA(0xF18D68u), ColorRGBA(0xFFE0C8u)},
	};
	inline constexpr int ThemeCount = 26;
	// IDs 15 through 22 are persisted user palettes.
	inline const Palette Seasons[] = {
		{"Summer", ColorRGBA(0x111819u), ColorRGBA(0x202D2Du), ColorRGBA(0x77D8B5u), ColorRGBA(0xE3FAF4u)},
		{"Autumn", ColorRGBA(0x181416u), ColorRGBA(0x332329u), ColorRGBA(0xDE9874u), ColorRGBA(0xFFECE2u)},
		{"Winter", ColorRGBA(0x12161Cu), ColorRGBA(0x222B37u), ColorRGBA(0xA3CEF1u), ColorRGBA(0xEDF6FFu)},
	};
	inline char *Slot(int I)
	{
		char *apSlots[] = {g_Config.m_EroPalette0, g_Config.m_EroPalette1, g_Config.m_EroPalette2, g_Config.m_EroPalette3, g_Config.m_EroPalette4, g_Config.m_EroPalette5, g_Config.m_EroPalette6, g_Config.m_EroPalette7};
		return apSlots[I - 15];
	}
	inline Palette Get(int I)
	{
		if(I < 0 || I >= ThemeCount)
			return {};
		if(I >= 23)
			return Seasons[I - 23];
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
	inline Palette Selected()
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
	// Frame-scoped preview. Never serialize draft colors or interpolated values.
	inline Palette Preview{};
	inline bool PreviewVisible = false;
	inline Palette Transition(Palette Target, double Now)
	{
		static Palette From = Target, Last = Target;
		static double Start = Now - 1;
		static int Id = g_Config.m_TcMenuTheme;
		static unsigned AccentColor = g_Config.m_UiColor;
		static Palette Previous = Target;
		if(Id != g_Config.m_TcMenuTheme || AccentColor != g_Config.m_UiColor ||
			Previous.m_Back != Target.m_Back || Previous.m_Panel != Target.m_Panel ||
			Previous.m_Accent != Target.m_Accent || Previous.m_Text != Target.m_Text)
		{
			Id = g_Config.m_TcMenuTheme;
			AccentColor = g_Config.m_UiColor;
			Previous = Target;
			From = Last;
			Start = Now;
		}
		const float Duration = EroMotion::Duration(.20f);
		if(Now - Start >= Duration)
		{
			Start = Now - 1;
			return Last = Target;
		}
		const float T = EroMotion::Ease(float((Now - Start) / Duration), EroMotion::IN_OUT_CUBIC);
		Last = {Target.m_pName, Blend(From.m_Back, Target.m_Back, T), Blend(From.m_Panel, Target.m_Panel, T), Blend(From.m_Accent, Target.m_Accent, T), Blend(From.m_Text, Target.m_Text, T)};
		return Last;
	}
	inline Palette Current()
	{
		auto P = Preview.m_pName ? Preview : Selected();
		// Keep bright custom backgrounds legible without modifying their stored values.
		auto Dark = [](ColorRGBA C, float Limit) {
			const float Peak = std::max({C.r, C.g, C.b});
			return Peak > Limit ? Blend(ColorRGBA(0, 0, 0), C, Limit / Peak) : C;
		};
		P.m_Back = Blend(Dark(P.m_Back, .24f), P.m_Accent, .055f);
		P.m_Panel = Blend(Dark(P.m_Panel, .32f), P.m_Accent, .09f);
		auto Filter = [](ColorRGBA C) {
			const float L = .213f * C.r + .715f * C.g + .072f * C.b;
			switch(g_Config.m_EroFilter)
			{
			case 1: return ColorRGBA(L, L, L, C.a);
			case 2: return ColorRGBA(C.r, C.g * .91f, C.b * .70f, C.a);
			case 3: return ColorRGBA(C.r * .78f, C.g * .94f, C.b, C.a);
			default: return C;
			}
		};
		const float Contrast = g_Config.m_EroContrast * .01f;
		P.m_Back = Blend(Filter(P.m_Back), ColorRGBA(0,0,0), Contrast);
		P.m_Panel = Blend(Filter(P.m_Panel), ColorRGBA(0,0,0), Contrast * .75f);
		P.m_Accent = Filter(P.m_Accent);
		P.m_Text = Readable(Blend(Filter(P.m_Text), ColorRGBA(1,1,1), Contrast), P.m_Panel);
		return Transition(P, double(time_get()) / time_freq());
	}
	inline ColorRGBA Secondary()
	{
		const auto P = Current();
		return Blend(P.m_Panel, P.m_Accent, .105f);
	}
	inline ColorRGBA NoticePanel(float Fade)
	{
		return Current().m_Panel.WithAlpha(.90f * Fade);
	}
}
#endif
