#ifndef GAME_CLIENT_COMPONENTS_ERO_BROWSER_STYLE_H
#define GAME_CLIENT_COMPONENTS_ERO_BROWSER_STYLE_H
#include "ero_themes.h"

#include <base/time.h>

#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <cmath>

namespace EroBrowserStyle
{
	void DrawNavigationIcon(CUi *pUi, ITextRender *pText, const CUIRect &R, const char *pIcon, ColorRGBA Color);

	inline EroThemes::Palette Palette() { return EroThemes::Current(); }

	// WCAG relative luminance in linear sRGB. The fallback is local to the UI.
	inline float SettingsLuminance(ColorRGBA Color)
	{
		auto Linear = [](float V) {
			return V <= .04045f ? V / 12.92f : std::pow((V + .055f) / 1.055f, 2.4f);
		};
		return .2126f * Linear(Color.r) + .7152f * Linear(Color.g) + .0722f * Linear(Color.b);
	}

	inline ColorRGBA SettingsInk(ColorRGBA Text, ColorRGBA Surface)
	{
		const float A = SettingsLuminance(Text);
		const float B = SettingsLuminance(Surface);
		if(std::max(A, B) + .05f >= 4.5f * (std::min(A, B) + .05f))
			return Text.WithAlpha(1);
		return B > .179128f ? ColorRGBA(0, 0, 0) : ColorRGBA(1, 1, 1);
	}

	inline ColorRGBA SettingsSurface()
	{
		const auto T = Palette();
		return EroThemes::Blend(T.m_Panel, T.m_Text, .04f).WithAlpha(1);
	}

	// Shared settings controls. Interaction stays with the original binding.
	inline void SettingsCard(const CUIRect &R)
	{
		const auto T = Palette();
		R.Draw(EroThemes::Blend(T.m_Panel, T.m_Text, .13f), IGraphics::CORNER_ALL, 6);
		CUIRect Inner;
		R.Margin(.65f, &Inner);
		Inner.Draw(SettingsSurface(), IGraphics::CORNER_ALL, 5.5f);
	}

	inline void SettingsSwitch(CUIRect R, float Value)
	{
		const auto T = Palette();
		const float H = std::min({16.f, R.h, R.w * .5f});
		R.HMargin((R.h - H) / 2, &R);
		R.Draw(EroThemes::Blend(EroThemes::Blend(T.m_Back, T.m_Text, .39f), T.m_Accent, Value), IGraphics::CORNER_ALL, H / 2);
		CUIRect{R.x + 2 + (R.w - H) * Value, R.y + 2, H - 4, H - 4}.Draw(ColorRGBA(1,1,1), IGraphics::CORNER_ALL, H / 2 - 2);
	}

	inline void SettingsRail(CUIRect R, float Fraction, bool Hot)
	{
		const auto T = Palette();
		R.HMargin((R.h - 5) / 2, &R);
		R.Draw(T.m_Text.WithAlpha(.32f), IGraphics::CORNER_ALL, 2);
		R.w *= std::clamp(Fraction, 0.f, 1.f);
		if(R.w > 0)
			R.Draw(T.m_Accent, IGraphics::CORNER_ALL, std::min(2.f, R.w / 2));
		CUIRect{R.x + R.w - 6.5f, R.y - 4, 13, 13}.Draw(Hot ? T.m_Text : EroThemes::Blend(T.m_Accent, T.m_Text, .65f), IGraphics::CORNER_ALL, 7);
	}

	inline bool Field(CUi *pUi, CLineInput *pInput, CUIRect R, float Size, const ColorRGBA &Fill)
	{
		CUIRect Clear;
		R.VSplitRight(R.h, &R, &Clear);
		bool Changed = pUi->DoEditBox(pInput, &R, Size, IGraphics::CORNER_L, {}, &Fill);
		Clear.Draw(Fill, IGraphics::CORNER_R, 3);
		if(pInput->GetString()[0])
		{
			pUi->DoLabel(&Clear, "×", Size, TEXTALIGN_MC);
			if(pUi->DoButtonLogic(pInput->GetClearButtonId(), 0, &Clear, BUTTONFLAG_LEFT))
			{
				pInput->Clear();
				pUi->SetActiveItem(pInput);
				Changed = true;
			}
		}
		return Changed;
	}

	inline CScrollRegionParams ScrollStyle()
	{
		CScrollRegionParams Params;
		Params.m_ScrollbarThickness = 10;
		Params.m_ScrollbarMargin = 2;
		const auto Theme = Palette();
		Params.m_RailBgColor = Palette().m_Text.WithAlpha(.075f);
		Params.m_SliderColor = EroThemes::Blend(Theme.m_Panel, Theme.m_Accent, .34f);
		Params.m_SliderColorHover = EroThemes::Blend(Theme.m_Panel, Theme.m_Accent, .54f);
		Params.m_SliderColorGrabbed = EroThemes::Blend(Theme.m_Panel, Theme.m_Accent, .78f);
		return Params;
	}

	inline void Divider(const CUIRect &R)
	{
		CUIRect{R.x, R.y + R.h - 1, R.w, 1}.Draw(Palette().m_Text.WithAlpha(.075f), 0, 0);
	}

	inline bool Disclosure(CUi *pUi, const void *pId, CUIRect R, const char *pLabel, bool Open)
	{
		Divider(R);
		CUIRect Arrow;
		R.VSplitLeft(18, &Arrow, nullptr);
		const bool Click = pUi->DoButtonLogic(pId, 0, &R, BUTTONFLAG_LEFT);
		R.VSplitLeft(18, nullptr, &R);
		pUi->DoLabel(&Arrow, Open ? "−" : "+", 12, TEXTALIGN_MC);
		pUi->DoLabel(&R, pLabel, 12, TEXTALIGN_ML);
		return Click;
	}

	// Short-lived visual state only. The control's binding is never interpolated.
	inline float Motion(const void *pId, float Target, bool Toggle = false, float Seconds = 0)
	{
		struct CState
		{
			const void *m_pId;
			int64_t m_Last;
			EroMotion::CTrack m_Track;
		};
		static CState s_aState[2][512]{};
		const auto Hash = reinterpret_cast<uintptr_t>(pId) * uintptr_t(2654435761u);
		const auto Now = time_get();
		auto *pState = &s_aState[Toggle][(Hash >> 16) & 511];
		for(unsigned i = 0; i < 4; ++i)
		{
			auto &Entry = s_aState[Toggle][((Hash >> 16) + i) & 511];
			if(Entry.m_pId == pId)
			{
				pState = &Entry;
				break;
			}
			if(Entry.m_Last < pState->m_Last)
				pState = &Entry;
		}
		const float Dt = float(Now - pState->m_Last) / time_freq();
		const bool Reset = pState->m_pId != pId || Dt > .25f;
		pState->m_pId = pId;
		pState->m_Last = Now;
		const float Base = Seconds > 0 ? Seconds : Toggle ? .15f : Target == 1 ? .07f : .08f;
		return pState->m_Track.Update(double(Now) / time_freq(), Target, Reset ? 0 : EroMotion::Duration(Base));
	}

	inline float Feedback(CUi *pUi, const void *pId, const CUIRect &R)
	{
		return Motion(pId, pUi->ActiveItem() == pId ? 1.f : pUi->MouseHovered(&R) ? .5f : 0.f);
	}

	// Settings share geometry with their hit targets. Motion only changes paint.
	inline bool SettingsColumns(const CUIRect &R, CUIRect &Left, CUIRect &Right, float Minimum = 264.f)
	{
		if(R.w < Minimum * 2 + 8)
			return false;
		R.VSplitMid(&Left, &Right, 8);
		return true;
	}

	inline void SettingsHeading(CUi *pUi, ITextRender *pText, CUIRect R, const char *pIcon, const char *pLabel)
	{
		const auto T = Palette();
		const auto Old = pText->GetTextColor();
		CUIRect Icon;
		R.VSplitLeft(22, &Icon, &R);
		pText->SetFontPreset(EFontPreset::ICON_FONT);
		pText->TextColor(SettingsInk(T.m_Accent, SettingsSurface()));
		pUi->DoLabel(&Icon, pIcon, 11, TEXTALIGN_ML);
		pText->SetFontPreset(EFontPreset::DEFAULT_FONT);
		pText->TextColor(SettingsInk(T.m_Text, SettingsSurface()));
		const float Width = pText->TextWidth(13.f, pLabel);
		pUi->DoLabel(&R, pLabel, 13.f * std::clamp((R.w - 3) / std::max(1.f, Width), .65f, 1.f), TEXTALIGN_ML, {.m_MaxWidth = R.w, .m_EllipsisAtEnd = true});
		pText->TextColor(Old);
	}

	inline ColorRGBA SettingsSegment(CUi *pUi, const void *pId, CUIRect R, bool Active)
	{
		const auto T = Palette();
		const float Select = Motion(pId, Active ? 1.f : 0.f, true, .14f);
		const float Light = Feedback(pUi, pId, R);
		const auto Base = EroThemes::Blend(T.m_Panel, T.m_Text, .055f);
		const auto Fill = EroThemes::Blend(Base, T.m_Accent, .20f * Select + .16f * Light);
		R.Draw(Fill, IGraphics::CORNER_ALL, std::min(5.f, R.h * .22f));
		if(Select > .01f)
			CUIRect{R.x + 5, R.y + R.h - 2, std::max(1.f, R.w - 10), 1.5f}.Draw(T.m_Accent.WithAlpha(Select), 0, 0);
		return Fill;
	}

	inline bool SettingsReset(CUi *pUi, ITextRender *pText, const void *pId, CUIRect R)
	{
		SettingsSegment(pUi, pId, R, false);
		const auto Old = pText->GetTextColor();
		pText->SetFontPreset(EFontPreset::ICON_FONT);
		pText->TextColor(Palette().m_Text);
		pUi->DoLabel(&R, "\uF0E2", 11, TEXTALIGN_MC);
		pText->SetFontPreset(EFontPreset::DEFAULT_FONT);
		pText->TextColor(Old);
		return pUi->DoButtonLogic(pId, 0, &R, BUTTONFLAG_LEFT);
	}

	inline void SettingsListRow(CUi *pUi, const void *pId, CUIRect R)
	{
		const auto T = Palette();
		const float Light = Feedback(pUi, pId, R);
		if(Light > .01f)
			R.Draw(T.m_Accent.WithAlpha(.13f * Light), IGraphics::CORNER_ALL, 4);
		CUIRect{R.x + 3, R.y + R.h - .5f, R.w - 6, .5f}.Draw(T.m_Text.WithAlpha(.075f), 0, 0);
	}

	inline void SwitchRow(CUi *pUi, const void *pId, CUIRect R, const char *pLabel, bool On)
	{
		SettingsListRow(pUi, pId, R);
		CUIRect Track;
		R.VSplitRight(34, &R, &Track);
		R.VSplitRight(4, &R, nullptr);
		pUi->DoLabel(&R, pLabel, 11.5f, TEXTALIGN_ML, {.m_MaxWidth = R.w, .m_EllipsisAtEnd = true});
		SettingsSwitch(Track, Motion(pId, On ? 1.f : 0.f, true));
	}

	// One transition per visible surface. Never retain list entries or move hitboxes.
	struct CPageFade
	{
		unsigned m_Key = 0;
		double m_Start = -1;
		void Draw(const CUIRect &Bounds, unsigned Key, float Seconds = .20f)
		{
			const double Now = EroMotion::Now();
			if(m_Key != Key)
			{
				m_Key = Key;
				m_Start = Now;
			}
			if(m_Start < 0)
				return;
			const float Left = 1 - EroMotion::Enter(Now - m_Start, Seconds);
			if(Left <= 0)
			{
				m_Start = -1;
				return;
			}
			Bounds.Draw(EroThemes::Current().m_Back.WithAlpha(.42f * Left), IGraphics::CORNER_ALL, 5);
		}
	};

	inline bool SkinChip(CUi *pUi, const void *pId, const char *pText, CUIRect R, bool Active = false)
	{
		auto Bg = EroBrowserStyle::SettingsSegment(pUi, pId, R, Active);
		SLabelProperties Props;
		Props.SetColor(EroBrowserStyle::SettingsInk(Palette().m_Text, Bg));
		Props.m_MaxWidth = R.w - 4;
		Props.m_EllipsisAtEnd = true;
		if(*pText)
			pUi->DoLabel(&R, pText, 12, TEXTALIGN_MC, Props);
		return pUi->DoButtonLogic(pId, 0, &R, BUTTONFLAG_LEFT) != 0;
	}
	inline bool SkinSwitch(CUi *pUi, const void *pId, const char *pLabel, bool On, const CUIRect *pRect)
	{
		EroBrowserStyle::SwitchRow(pUi, pId, *pRect, pLabel, On);
		return pUi->DoButtonLogic(pId, 0, pRect, BUTTONFLAG_LEFT) != 0;
	}
	inline float SkinCard(CUi *pUi, const void *pId, CUIRect Card, bool Active)
	{
		const auto Theme = Palette();
		const auto Tile = EroThemes::Blend(Theme.m_Panel, Theme.m_Text, .045f);
		const float Hot = EroBrowserStyle::Feedback(pUi, pId, Card);
		const float Selected = EroBrowserStyle::Motion(pId, Active ? 1.f : 0.f, true, .16f);
		const auto Surface = EroThemes::Blend(Tile, Theme.m_Accent, .18f * Hot + .23f * Selected);
		Card.Draw(Surface, IGraphics::CORNER_ALL, 9);
		if(Selected > .01f)
			CUIRect{Card.x + 8, Card.y + Card.h - 2, Card.w - 16, 2}.Draw(Theme.m_Accent.WithAlpha(Selected), IGraphics::CORNER_ALL, 1);
		return Hot;
	}
	inline bool SkinSearch(CUi *pUi, CLineInput *pInput, CUIRect QuickSearch, bool Focus)
	{
		if(Focus)
		{
			pUi->SetActiveItem(pInput);
			pInput->SelectAll();
		}
		pInput->SetEmptyText(Localize("Search skins"));
		return Field(pUi, pInput, QuickSearch, 13, Palette().m_Panel);
	}
	inline bool Tab(CUi *pUi, const void *pId, const char *pLabel, bool Active, const CUIRect *pRect, const EroThemes::Palette &T, float Size)
	{
		const CUIRect &R = *pRect;
		if(const float Hot = Feedback(pUi, pId, R); Hot > 0)
			R.Draw(T.m_Accent.WithAlpha(.15f * Hot), 0, 0);
		const float Selected = Motion(pId, Active ? 1.f : 0.f, true, .18f);
		if(Selected > 0)
		{
			R.Draw(T.m_Accent.WithAlpha(.14f * Selected), IGraphics::CORNER_ALL, 3);
			const float Width = std::max(0.f, R.w - 8) * Selected;
			CUIRect{R.x + (R.w - Width) / 2, R.y + R.h - 2, Width, 2}.Draw(T.m_Accent.WithAlpha(Selected), 0, 0);
		}
		SLabelProperties Props;
		Props.SetColor(T.m_Text.WithAlpha(.78f + .22f * Selected));
		pUi->DoLabel(&R, pLabel, Size, TEXTALIGN_MC, Props);
		return pUi->DoButtonLogic(pId, Active, &R, BUTTONFLAG_LEFT);
	}
}
#endif
