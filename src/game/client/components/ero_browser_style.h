#ifndef GAME_CLIENT_COMPONENTS_ERO_BROWSER_STYLE_H
#define GAME_CLIENT_COMPONENTS_ERO_BROWSER_STYLE_H
#include "ero_themes.h"
#include <base/time.h>

#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_scrollregion.h>

namespace EroBrowserStyle
{
	void DrawNavigationIcon(CUi *pUi, ITextRender *pText, const CUIRect &R, const char *pIcon, ColorRGBA Color);

	inline EroThemes::Palette Palette() { return EroThemes::Current(); }

	// Shared settings controls. Interaction stays with the original binding.
	inline void SettingsCard(const CUIRect &R)
	{
		const auto T = Palette();
		R.Draw(EroThemes::Blend(T.m_Panel, T.m_Text, .045f), IGraphics::CORNER_ALL, 6);
	}

	inline void SettingsSwitch(CUIRect R, float Value)
	{
		const auto T = Palette();
		const float H = std::min({13.f, R.h, R.w * .5f});
		R.HMargin((R.h - H) / 2, &R);
		R.Draw(EroThemes::Blend(EroThemes::Blend(T.m_Back, T.m_Text, .24f), T.m_Accent, Value), IGraphics::CORNER_ALL, H / 2);
		CUIRect{R.x + 2 + (R.w - H) * Value, R.y + 2, H - 4, H - 4}.Draw(ColorRGBA(1,1,1), IGraphics::CORNER_ALL, H / 2 - 2);
	}

	inline void SettingsRail(CUIRect R, float Fraction, bool Hot)
	{
		const auto T = Palette();
		R.HMargin((R.h - 4) / 2, &R);
		R.Draw(T.m_Text.WithAlpha(.16f), IGraphics::CORNER_ALL, 2);
		R.w *= std::clamp(Fraction, 0.f, 1.f);
		if(R.w > 0)
			R.Draw(T.m_Accent, IGraphics::CORNER_ALL, std::min(2.f, R.w / 2));
		CUIRect{R.x + R.w - 5, R.y - 3, 10, 10}.Draw(Hot ? T.m_Text : EroThemes::Blend(T.m_Accent, T.m_Text, .65f), IGraphics::CORNER_ALL, 5);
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

	inline void SwitchRow(CUi *pUi, const void *pId, CUIRect R, const char *pLabel, bool On, const EroThemes::Palette &T)
	{
		Divider(R);
		CUIRect Track;
		R.VSplitRight(27, &R, &Track);
		pUi->DoLabel(&R, pLabel, 12, TEXTALIGN_ML);
		Track.HMargin((Track.h - 13) / 2, &Track);
		const float Phase = Motion(pId, On ? 1.f : 0.f, true);
		Track.Draw(EroThemes::Blend(T.m_Text.WithAlpha(.19f), T.m_Accent, Phase), IGraphics::CORNER_ALL, 6.5f);
		CUIRect{Track.x + 2 + 14 * Phase, Track.y + 2, 9, 9}.Draw(ColorRGBA(1, 1, 1), IGraphics::CORNER_ALL, 4.5f);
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
