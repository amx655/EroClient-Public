#ifndef GAME_CLIENT_COMPONENTS_ERO_BROWSER_STYLE_H
#define GAME_CLIENT_COMPONENTS_ERO_BROWSER_STYLE_H
#include "ero_themes.h"

#include <game/client/lineinput.h>
#include <game/client/ui.h>
#include <game/client/ui_scrollregion.h>

namespace EroBrowserStyle
{
	// Neutral shell surfaces keep theme accents and text independent of the backdrop.
	inline constexpr ColorRGBA Background(0x111115u);
	inline constexpr ColorRGBA Panel(0x17171Bu);
	inline constexpr ColorRGBA Secondary(0x202024u);

	inline EroThemes::Palette Palette()
	{
		auto T = EroThemes::Current();
		T.m_Back = Background;
		T.m_Panel = Panel;
		T.m_Text = EroThemes::Blend(ColorRGBA(0xeeeeefu), T.m_Text, .15f);
		return T;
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
		Params.m_RailBgColor = ColorRGBA(1, 1, 1, .055f);
		Params.m_SliderColor = ColorRGBA(0x50515bu);
		Params.m_SliderColorHover = ColorRGBA(0x686a74u);
		Params.m_SliderColorGrabbed = ColorRGBA(0x858793u);
		return Params;
	}

	inline void Divider(const CUIRect &R)
	{
		CUIRect{R.x, R.y + R.h - 1, R.w, 1}.Draw(ColorRGBA(1, 1, 1, .055f), 0, 0);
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

	inline void SwitchRow(CUi *pUi, CUIRect R, const char *pLabel, bool On, const EroThemes::Palette &T)
	{
		Divider(R);
		CUIRect Track;
		R.VSplitRight(27, &R, &Track);
		pUi->DoLabel(&R, pLabel, 12, TEXTALIGN_ML);
		Track.HMargin((Track.h - 13) / 2, &Track);
		Track.Draw(On ? T.m_Accent : ColorRGBA(1, 1, 1, .19f), IGraphics::CORNER_ALL, 6.5f);
		CUIRect{Track.x + (On ? 16 : 2), Track.y + 2, 9, 9}.Draw(ColorRGBA(1, 1, 1), IGraphics::CORNER_ALL, 4.5f);
	}

	inline bool Tab(CUi *pUi, const void *pId, const char *pLabel, bool Active, const CUIRect *pRect, const EroThemes::Palette &T, float Size)
	{
		const CUIRect &R = *pRect;
		if(pUi->MouseHovered(&R))
			R.Draw(ColorRGBA(1, 1, 1, .04f), 0, 0);
		if(Active)
			CUIRect{R.x + 4, R.y + R.h - 2, R.w - 8, 2}.Draw(T.m_Accent, 0, 0);
		SLabelProperties Props;
		Props.SetColor(T.m_Text.WithAlpha(Active ? 1.f : .78f));
		pUi->DoLabel(&R, pLabel, Size, TEXTALIGN_MC, Props);
		return pUi->DoButtonLogic(pId, Active, &R, BUTTONFLAG_LEFT);
	}
}
#endif
