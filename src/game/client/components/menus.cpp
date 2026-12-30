#include <engine/shared/ero_typography.h>
#include "ero_friends.h"
#include "ero_performance.h"
#include "ero_team.h"
#include "ero_widgets.h"
#include "ero_hud_draft.h"
#include "ero_session.h"
#include "ero_lab.h"
#include "ero_experience.h"
#include "ero_migration.h"
#include <engine/shared/ero_connect.h>
#include "ero_browser_style.h"
#include <array>
#include <initializer_list>
#include <game/version.h>
/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */

#include "menus.h"
#include "ero_market.h"
#include "ero_backgrounds.h"

#include <base/color.h>
#include <base/dbg.h>
#include <base/fs.h>
#include <base/log.h>
#include <base/str.h>
#include <base/time.h>
#include <base/vmath.h>

#include <engine/client.h>
#include <engine/client/updater.h>
#include <engine/config.h>
#include <engine/editor.h>
#include <engine/font_icons.h>
#include <engine/friends.h>
#include <engine/gfx/image_manipulation.h>
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <generated/client_data.h>
#include <generated/protocol.h>

#include <game/client/animstate.h>
#include <game/client/components/binds.h>
#include <game/client/components/console.h>
#include <game/client/components/key_binder.h>
#include <game/client/components/menu_background.h>
#include <game/client/components/sounds.h>
#include <game/client/gameclient.h>
#include <game/client/ui_listbox.h>
#include <game/localization.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

using namespace std::chrono_literals;

ColorRGBA CMenus::ms_GuiColor;
ColorRGBA CMenus::ms_ColorTabbarInactiveOutgame;
ColorRGBA CMenus::ms_ColorTabbarActiveOutgame;
ColorRGBA CMenus::ms_ColorTabbarHoverOutgame;
ColorRGBA CMenus::ms_ColorTabbarInactive;
ColorRGBA CMenus::ms_ColorTabbarActive = ColorRGBA(0, 0, 0, 0.5f);
ColorRGBA CMenus::ms_ColorTabbarHover;
ColorRGBA CMenus::ms_ColorTabbarInactiveIngame;
ColorRGBA CMenus::ms_ColorTabbarActiveIngame;
ColorRGBA CMenus::ms_ColorTabbarHoverIngame;

float CMenus::ms_ButtonHeight = 25.0f;
float CMenus::ms_ListheaderHeight = 17.0f;

CMenus::CMenus()
{
	m_Popup = POPUP_NONE;
	m_MenuPage = 0;
	m_GamePage = PAGE_GAME;

	m_NeedRestartGraphics = false;
	m_NeedRestartSound = false;
	m_NeedSendinfo = false;
	m_NeedSendDummyinfo = false;
	m_MenuActive = true;
	m_ShowStart = true;

	str_copy(m_aCurrentDemoFolder, "demos");
	m_DemolistStorageType = IStorage::TYPE_ALL;

	m_DemoPlayerState = DEMOPLAYER_NONE;
	m_Dummy = false;

	for(SUIAnimator &Animator : m_aAnimatorsSettingsTab)
	{
		Animator.m_YOffset = -2.5f;
		Animator.m_HOffset = 5.0f;
		Animator.m_WOffset = 5.0f;
		Animator.m_RepositionLabel = true;
	}

	for(SUIAnimator &Animator : m_aAnimatorsBigPage)
	{
		Animator.m_YOffset = -5.0f;
		Animator.m_HOffset = 5.0f;
	}

	for(SUIAnimator &Animator : m_aAnimatorsSmallPage)
	{
		Animator.m_YOffset = -2.5f;
		Animator.m_HOffset = 2.5f;
	}

	m_PasswordInput.SetBuffer(g_Config.m_Password, sizeof(g_Config.m_Password));
	m_PasswordInput.SetHidden(true);
}

int CMenus::DoButton_Toggle(const void *pId, int Checked, const CUIRect *pRect, bool Active, const unsigned Flags)
{
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_GUIBUTTONS].m_Id);
	Graphics()->QuadsBegin();
	if(!Active)
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 0.5f);
	Graphics()->SelectSprite(Checked ? SPRITE_GUIBUTTON_ON : SPRITE_GUIBUTTON_OFF);
	IGraphics::CQuadItem QuadItem(pRect->x, pRect->y, pRect->w, pRect->h);
	Graphics()->QuadsDrawTL(&QuadItem, 1);
	if(Ui()->HotItem() == pId && Active)
	{
		Graphics()->SelectSprite(SPRITE_GUIBUTTON_HOVER);
		QuadItem = IGraphics::CQuadItem(pRect->x, pRect->y, pRect->w, pRect->h);
		Graphics()->QuadsDrawTL(&QuadItem, 1);
	}
	Graphics()->QuadsEnd();

	return Active ? Ui()->DoButtonLogic(pId, Checked, pRect, Flags) : 0;
}

int CMenus::DoButton_Menu(CButtonContainer *pButtonContainer, const char *pText, int Checked, const CUIRect *pRect, const unsigned Flags, const char *pImageName, int Corners, float Rounding, float FontFactor, ColorRGBA Color)
{
	CUIRect Text = *pRect;

	if(Checked)
		Color = ColorRGBA(0.6f, 0.6f, 0.6f, 0.5f);
	const float Light = EroBrowserStyle::Feedback(Ui(), pButtonContainer, *pRect);
	if(Light > 0)
		Color = EroThemes::Blend(Color, EroThemes::Current().m_Accent, .23f * Light);

	pRect->Draw(Color, Corners, Rounding);

	if(pImageName)
	{
		CUIRect Image;
		pRect->VSplitRight(pRect->h * 4.0f, &Text, &Image); // always correct ratio for image

		// render image
		const CMenuImage *pImage = FindMenuImage(pImageName);
		if(pImage)
		{
			Graphics()->TextureSet(Ui()->HotItem() == pButtonContainer ? pImage->m_OrgTexture : pImage->m_GreyTexture);
			Graphics()->WrapClamp();
			Graphics()->QuadsBegin();
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
			IGraphics::CQuadItem QuadItem(Image.x, Image.y, Image.w, Image.h);
			Graphics()->QuadsDrawTL(&QuadItem, 1);
			Graphics()->QuadsEnd();
			Graphics()->WrapNormal();
		}
	}

	Text.HMargin(pRect->h >= 20.0f ? 2.0f : 1.0f, &Text);
	Text.HMargin((Text.h * FontFactor) / 2.0f, &Text);
	Ui()->DoLabel(&Text, pText, Text.h * CUi::ms_FontmodHeight, TEXTALIGN_MC);

	return Ui()->DoButtonLogic(pButtonContainer, Checked, pRect, Flags);
}

int CMenus::DoButton_MenuTab(CButtonContainer *pButtonContainer, const char *pText, int Checked, const CUIRect *pRect, int Corners, SUIAnimator * /*pAnimator*/, const ColorRGBA *pDefaultColor, const ColorRGBA *pActiveColor, const ColorRGBA *pHoverColor, float EdgeRounding, const CCommunityIcon *pCommunityIcon)
{
	const CUIRect Rect = *pRect;
	const float Light = EroBrowserStyle::Feedback(Ui(), pButtonContainer, Rect);
	const ColorRGBA Base = pDefaultColor ? *pDefaultColor : ms_ColorTabbarInactive;
	const ColorRGBA Hover = pHoverColor ? *pHoverColor : ms_ColorTabbarHover;
	const ColorRGBA Selected = pActiveColor ? *pActiveColor : ms_ColorTabbarActive;
	const float Selection = EroBrowserStyle::Motion(pButtonContainer, Checked ? 1.f : 0.f, true, .16f);
	const auto Fill = EroThemes::Blend(EroThemes::Blend(Base, Hover, std::min(1.f, Light * 2)), Selected, Selection);
	Rect.Draw(EroThemes::Blend(Fill, EroThemes::Current().m_Accent, .17f * Light), Corners, EdgeRounding);

	if(pCommunityIcon)
	{
		CUIRect CommunityIcon;
		Rect.Margin(2.0f, &CommunityIcon);
		m_CommunityIcons.Render(pCommunityIcon, CommunityIcon, true);
	}
	else
	{
		CUIRect Label;
		Rect.HMargin(2.0f, &Label);
		Ui()->DoLabel(&Label, pText, Label.h * CUi::ms_FontmodHeight, TEXTALIGN_MC);
	}

	const int Result = Ui()->DoButtonLogic(pButtonContainer, Checked, pRect, BUTTONFLAG_LEFT);
	if(Result)
		EroExperience::Feedback(EroExperience::TAB);
	return Result;
}

int CMenus::DoButton_GridHeader(const void *pId, const char *pText, int Checked, const CUIRect *pRect, int Align)
{
	if(Checked == 2)
		pRect->Draw(ColorRGBA(1, 0.98f, 0.5f, 0.55f), IGraphics::CORNER_T, 5.0f);
	else if(Checked)
		pRect->Draw(ColorRGBA(1, 1, 1, 0.5f), IGraphics::CORNER_T, 5.0f);

	CUIRect Temp;
	pRect->VMargin(5.0f, &Temp);
	Ui()->DoLabel(&Temp, pText, pRect->h * CUi::ms_FontmodHeight, Align);
	return Ui()->DoButtonLogic(pId, Checked, pRect, BUTTONFLAG_LEFT);
}

int CMenus::DoButton_Favorite(const void *pButtonId, const void *pParentId, bool Checked, const CUIRect *pRect)
{
	if(Checked || (pParentId != nullptr && Ui()->HotItem() == pParentId) || Ui()->HotItem() == pButtonId)
	{
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
		const float Alpha = Ui()->HotItem() == pButtonId ? 0.2f : 0.0f;
		TextRender()->TextColor(Checked ? ColorRGBA(1.0f, 0.85f, 0.3f, 0.8f + Alpha) : ColorRGBA(0.5f, 0.5f, 0.5f, 0.8f + Alpha));
		SLabelProperties Props;
		Props.m_MaxWidth = pRect->w;
		Ui()->DoLabel(pRect, FontIcon::STAR, 12.0f, TEXTALIGN_MC, Props);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	}
	return Ui()->DoButtonLogic(pButtonId, 0, pRect, BUTTONFLAG_LEFT);
}

int CMenus::DoButton_CheckBox_Common(const void *pId, const char *pText, const char *pBoxText, const CUIRect *pRect, const unsigned Flags)
{
	CUIRect Box, Label;
	pRect->VSplitLeft(pRect->h, &Box, &Label);
	Label.VSplitLeft(5.0f, nullptr, &Label);

	Box.Margin(2.0f, &Box);
	Box.Draw(ColorRGBA(1, 1, 1, 0.25f * Ui()->ButtonColorMul(pId)), IGraphics::CORNER_ALL, 3.0f);

	const bool Checkable = *pBoxText == 'X';
	if(Checkable)
	{
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT);
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		Ui()->DoLabel(&Box, FontIcon::XMARK, Box.h * CUi::ms_FontmodHeight, TEXTALIGN_MC);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	}
	else
	{
		Ui()->DoLabel(&Box, pBoxText, Box.h * CUi::ms_FontmodHeight, TEXTALIGN_MC);
	}

	TextRender()->SetRenderFlags(0);
	Ui()->DoLabel(&Label, pText, Box.h * CUi::ms_FontmodHeight, TEXTALIGN_ML);

	const int Result = Ui()->DoButtonLogic(pId, 0, pRect, Flags);
	if(Result)
		EroExperience::Feedback(EroExperience::TOGGLE);
	return Result;
}

bool CMenus::DoLine_RadioMenu(CUIRect &View, const char *pLabel, std::vector<CButtonContainer> &vButtonContainers, const std::vector<const char *> &vLabels, const std::vector<int> &vValues, int &Value)
{
	dbg_assert(vButtonContainers.size() == vValues.size(), "vButtonContainers and vValues must have the same size");
	dbg_assert(vButtonContainers.size() == vLabels.size(), "vButtonContainers and vLabels must have the same size");
	const int N = vButtonContainers.size();
	const float Spacing = 2.0f;
	const float ButtonHeight = 20.0f;
	CUIRect Label, Buttons;
	View.HSplitTop(Spacing, nullptr, &View);
	View.HSplitTop(ButtonHeight, &Buttons, &View);
	Buttons.VSplitMid(&Label, &Buttons, 10.0f);
	Buttons.HMargin(2.0f, &Buttons);
	Ui()->DoLabel(&Label, pLabel, 13.0f, TEXTALIGN_ML);
	const float W = Buttons.w / N;
	bool Pressed = false;
	for(int i = 0; i < N; ++i)
	{
		CUIRect Button;
		Buttons.VSplitLeft(W, &Button, &Buttons);
		int Corner = IGraphics::CORNER_NONE;
		if(i == 0)
			Corner = IGraphics::CORNER_L;
		if(i == N - 1)
			Corner = IGraphics::CORNER_R;
		if(DoButton_Menu(&vButtonContainers[i], vLabels[i], vValues[i] == Value, &Button, BUTTONFLAG_LEFT, nullptr, Corner))
		{
			Pressed = true;
			Value = vValues[i];
		}
	}
	return Pressed;
}

ColorHSLA CMenus::DoLine_ColorPicker(CButtonContainer *pResetId, const float LineSize, const float LabelSize, const float BottomMargin, CUIRect *pMainRect, const char *pText, unsigned int *pColorValue, const ColorRGBA DefaultColor, bool CheckBoxSpacing, int *pCheckBoxValue, bool Alpha)
{
	CUIRect Section, ColorPickerButton, ResetButton, Label;

	pMainRect->HSplitTop(LineSize, &Section, pMainRect);
	pMainRect->HSplitTop(BottomMargin, nullptr, pMainRect);

	Section.VSplitRight(60.0f, &Section, &ResetButton);
	Section.VSplitRight(8.0f, &Section, nullptr);
	Section.VSplitRight(Section.h, &Section, &ColorPickerButton);
	Section.VSplitRight(8.0f, &Label, nullptr);

	if(pCheckBoxValue != nullptr)
	{
		Label.Margin(2.0f, &Label);
		if(DoButton_CheckBox(pCheckBoxValue, pText, *pCheckBoxValue, &Label))
			*pCheckBoxValue ^= 1;
	}
	else if(CheckBoxSpacing)
	{
		Label.VSplitLeft(Label.h + 5.0f, nullptr, &Label);
	}
	if(pCheckBoxValue == nullptr)
	{
		Ui()->DoLabel(&Label, pText, LabelSize, TEXTALIGN_ML);
	}

	const ColorHSLA PickedColor = DoButton_ColorPicker(&ColorPickerButton, pColorValue, Alpha);

	ResetButton.HMargin(2.0f, &ResetButton);
	if(DoButton_Menu(pResetId, Localize("Reset"), 0, &ResetButton, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4.0f, 0.1f, ColorRGBA(1.0f, 1.0f, 1.0f, 0.25f)))
	{
		*pColorValue = color_cast<ColorHSLA>(DefaultColor).Pack(Alpha);
	}

	return PickedColor;
}

ColorHSLA CMenus::DoButton_ColorPicker(const CUIRect *pRect, unsigned int *pHslaColor, bool Alpha)
{
	ColorHSLA HslaColor = ColorHSLA(*pHslaColor, Alpha);

	ColorRGBA Outline = ColorRGBA(1.0f, 1.0f, 1.0f, 0.25f);
	Outline.a *= Ui()->ButtonColorMul(pHslaColor);

	CUIRect Rect;
	pRect->Margin(3.0f, &Rect);

	pRect->Draw(Outline, IGraphics::CORNER_ALL, 4.0f);
	Rect.Draw(color_cast<ColorRGBA>(HslaColor), IGraphics::CORNER_ALL, 4.0f);

	if(Ui()->DoButtonLogic(pHslaColor, 0, pRect, BUTTONFLAG_LEFT))
	{
		m_ColorPickerPopupContext.m_pHslaColor = pHslaColor;
		m_ColorPickerPopupContext.m_HslaColor = HslaColor;
		m_ColorPickerPopupContext.m_HsvaColor = color_cast<ColorHSVA>(HslaColor);
		m_ColorPickerPopupContext.m_RgbaColor = color_cast<ColorRGBA>(m_ColorPickerPopupContext.m_HsvaColor);
		m_ColorPickerPopupContext.m_Alpha = Alpha;
		Ui()->ShowPopupColorPicker(Ui()->MouseX(), Ui()->MouseY(), &m_ColorPickerPopupContext);
	}
	else if(Ui()->IsPopupOpen(&m_ColorPickerPopupContext) && m_ColorPickerPopupContext.m_pHslaColor == pHslaColor)
	{
		HslaColor = color_cast<ColorHSLA>(m_ColorPickerPopupContext.m_HsvaColor);
	}

	return HslaColor;
}

int CMenus::DoButton_CheckBoxAutoVMarginAndSet(const void *pId, const char *pText, int *pValue, CUIRect *pRect, float VMargin)
{
	CUIRect CheckBoxRect;
	pRect->HSplitTop(VMargin, &CheckBoxRect, pRect);

	int Logic = DoButton_CheckBox_Common(pId, pText, *pValue ? "X" : "", &CheckBoxRect, BUTTONFLAG_LEFT);

	if(Logic)
		*pValue ^= 1;

	return Logic;
}

int CMenus::DoButton_CheckBox(const void *pId, const char *pText, int Checked, const CUIRect *pRect)
{
	return DoButton_CheckBox_Common(pId, pText, Checked ? "X" : "", pRect, BUTTONFLAG_LEFT);
}

int CMenus::DoButton_CheckBox_Number(const void *pId, const char *pText, int Checked, const CUIRect *pRect)
{
	char aBuf[16];
	str_format(aBuf, sizeof(aBuf), "%d", Checked);
	return DoButton_CheckBox_Common(pId, pText, aBuf, pRect, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
}

// Font Awesome 6 Free Solid, Fonticons, Inc. (SIL OFL 1.1, see license.txt).
namespace EroBrowserStyle
{
	static constexpr char Game[] = "\uF11B", Players[] = "\uF0C0", Info[] = "\uF05A", Ghost[] = "\uF6E2", Vote[] = "\uF772";
}
void EroBrowserStyle::DrawNavigationIcon(CUi *pUi, ITextRender *pText, const CUIRect &R, const char *pIcon, ColorRGBA Color)
{
	const auto Ink = pText->GetTextColor();
	const auto Outline = pText->GetTextOutlineColor();
	const auto Flags = pText->GetRenderFlags();
	pText->SetRenderFlags(0);
	pText->SetFontPreset(EFontPreset::ICON_FONT);
	pText->TextColor(Color);
	pText->TextOutlineColor(0, 0, 0, 0);
	pUi->DoLabel(&R, pIcon, std::min(16.f, std::min(R.w, R.h) * .66f), TEXTALIGN_MC);
	pText->TextOutlineColor(Outline);
	pText->TextColor(Ink);
	pText->SetFontPreset(EFontPreset::DEFAULT_FONT);
	pText->SetRenderFlags(Flags);
}

static void RenderPetalTrail(IGraphics *pGraphics, vec2 Pos, bool Offline)
{
	struct CPetal
	{
		vec2 m_Pos;
		double m_Start = -1;
	};
	static CPetal s_aPetals[12];
	static int s_Next = 0;
	static double s_Last = -1;
	static vec2 s_Pos;
	if(!Offline || g_Config.m_EroQuiet || g_Config.m_EroReduceFlash || !g_Config.m_EroBgAlpha || !g_Config.m_EroTransitions || !g_Config.m_EroHomeDetail || !g_Config.m_EroHomeEffects || !g_Config.m_EroBgEffect)
	{
		s_Last = -1;
		return;
	}
	const double Now = double(time_get()) / time_freq();
	if(s_Last < 0)
	{
		for(auto &Petal : s_aPetals)
			Petal.m_Start = -1;
		s_Last = Now;
		s_Pos = Pos;
	}
	if(Now - s_Last >= .06 / g_Config.m_EroHomeDetail && distance(s_Pos, Pos) > 7)
	{
		s_aPetals[s_Next] = {Pos, Now};
		s_Next = (s_Next + 1) % 12;
		s_Pos = Pos;
		s_Last = Now;
	}
	bool Drawing = false;
	for(const auto &Petal : s_aPetals)
	{
		const float T = float((Now - Petal.m_Start) / .36);
		if(T >= 1)
			continue;
		if(!Drawing)
		{
			pGraphics->TextureClear();
			pGraphics->QuadsBegin();
			Drawing = true;
		}
		const float Angle = float(fmod(Petal.m_Start * 17, 6.28)) + 2 * T;
		const vec2 C = Petal.m_Pos + vec2(6 * sinf(Angle), 12) * T;
		const vec2 U = vec2(cosf(Angle), sinf(Angle)) * (3.5f - T);
		const vec2 V = vec2(-U.y, U.x) * .54f;
		IGraphics::CFreeformItem Lobes[] = {{C - U, C - V, C + U * .55f, C + U - V * .6f},
			{C - U, C + V, C + U * .55f, C + U + V * .6f}};
		pGraphics->SetColor(1.f, .68f, .81f, (1 - T) * .00007f * g_Config.m_EroHomeEffects * g_Config.m_EroBgAlpha);
		pGraphics->QuadsDrawFreeform(Lobes, 2);
	}
	if(Drawing)
		pGraphics->QuadsEnd();
}

void CMenus::RenderMenubar(CUIRect Box, IClient::EClientState ClientState)
{
	CUIRect Button;

	int NewPage = -1;
	int ActivePage = -1;
	if(ClientState == IClient::STATE_OFFLINE)
	{
		ActivePage = m_MenuPage;
	}
	else if(ClientState == IClient::STATE_ONLINE)
	{
		ActivePage = m_GamePage;
	}
	else
	{
		dbg_assert_failed("Client state %d is invalid for RenderMenubar", ClientState);
	}

	const bool Browser = ClientState == IClient::STATE_OFFLINE && ActivePage >= PAGE_INTERNET && ActivePage <= PAGE_FAVORITE_COMMUNITY_5;
	const auto Palette = EroBrowserStyle::Palette();
	if(ClientState != IClient::STATE_OFFLINE)
		Box.Draw(Palette.m_Back.WithAlpha(.84f * EroMotion::Enter(EroMotion::Now() - m_MenuOpened, .14f)), IGraphics::CORNER_ALL, 4);
	else if(Browser)
		Box.Draw(Palette.m_Back, IGraphics::CORNER_T, 5);

	// First render buttons aligned from right side so remaining
	// width is known when rendering buttons from left side.
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);

	const float Slot = std::min(36.f, (Box.w - 8.f) / (Browser ? 16.f : 14.f));
	auto IconTab = [&](CButtonContainer *pId, const char *pIcon, bool Active, bool Alert = false) {
		const float Light = EroBrowserStyle::Feedback(Ui(), pId, Button);
		const float Selection = EroBrowserStyle::Motion(pId, Active ? 1.f : 0.f, true, .16f);
		EroBrowserStyle::DrawNavigationIcon(Ui(), TextRender(), Button, pIcon, Alert ? Palette.m_Accent : EroThemes::Blend(ColorRGBA(1, 1, 1), Palette.m_Accent, std::max(Light, Selection)));
		if(Selection > 0)
			CUIRect{Button.x + Slot * (.5f - .35f * Selection), Button.y + Button.h - 1.5f, Slot * .7f * Selection, 1.5f}.Draw(Palette.m_Accent.WithAlpha(Selection), 0, 0);
		const int Result = Ui()->DoButtonLogic(pId, Active, &Button, BUTTONFLAG_LEFT);
		if(Result)
			EroExperience::Feedback(EroExperience::TAB);
		return Result;
	};
	static bool MoreTools = false;
	if(Browser)
	{
		static CButtonContainer s_Back, s_Tools;
		Box.VSplitRight(Slot, &Box, &Button);
		if(IconTab(&s_Back, FontIcon::CHEVRON_LEFT, false))
			m_ShowStart = true;
		GameClient()->m_Tooltips.DoToolTip(&s_Back, &Button, Localize("Main menu"));
		Box.VSplitRight(Slot, &Box, &Button);
		if(IconTab(&s_Tools, FontIcon::ELLIPSIS, MoreTools))
			MoreTools = !MoreTools;
		GameClient()->m_Tooltips.DoToolTip(&s_Tools, &Button, Localize("More"));
	}
	if(!Browser || MoreTools)
	{
		Box.VSplitRight(Slot, &Box, &Button);
		static CButtonContainer s_QuitButton;
		if(IconTab(&s_QuitButton, FontIcon::POWER_OFF, false))
		{
			if(ProtectRun() || GameClient()->Editor()->HasUnsavedData() || (GameClient()->CurrentRaceTime() / 60 >= g_Config.m_ClConfirmQuitTime && g_Config.m_ClConfirmQuitTime >= 0) || m_MenusIngameTouchControls.UnsavedChanges() || GameClient()->m_TouchControls.HasEditingChanges())
			{
				m_Popup = POPUP_QUIT;
			}
			else
			{
				Client()->Quit();
			}
		}
		GameClient()->m_Tooltips.DoToolTip(&s_QuitButton, &Button, Localize("Quit"));

		Box.VSplitRight(Slot, &Box, &Button);
		static CButtonContainer s_MarketButton;
		if(IconTab(&s_MarketButton, FontIcon::LAYER_GROUP, ActivePage == PAGE_ERO_MARKET))
			NewPage = PAGE_ERO_MARKET;
		GameClient()->m_Tooltips.DoToolTip(&s_MarketButton, &Button, "Ero Market");
	}
	Box.VSplitRight(Slot, &Box, &Button);
	static CButtonContainer s_SettingsButton;
	if(IconTab(&s_SettingsButton, FontIcon::GEAR, ActivePage == PAGE_SETTINGS))
	{
		NewPage = PAGE_SETTINGS;
	}
	GameClient()->m_Tooltips.DoToolTip(&s_SettingsButton, &Button, Localize("Settings"));

	if(!Browser || MoreTools)
	{

		Box.VSplitRight(Slot, &Box, &Button);
		static CButtonContainer s_EditorButton;
		if(IconTab(&s_EditorButton, FontIcon::PEN_TO_SQUARE, false))
		{
			g_Config.m_ClEditor = 1;
		}
		GameClient()->m_Tooltips.DoToolTip(&s_EditorButton, &Button, Localize("Editor"));

	}
	if(ClientState == IClient::STATE_OFFLINE)
	{
		if(!Browser || MoreTools)
		{

			Box.VSplitRight(Slot, &Box, &Button);
			static CButtonContainer s_DemoButton;
			if(IconTab(&s_DemoButton, FontIcon::CLAPPERBOARD, ActivePage == PAGE_DEMOS))
			{
				NewPage = PAGE_DEMOS;
			}
			GameClient()->m_Tooltips.DoToolTip(&s_DemoButton, &Button, Localize("Demos"));


		}
		Box.VSplitLeft(Browser ? std::min(112.f, Slot * 3) : Slot, &Button, &Box);

		bool GotNewsOrUpdate = false;

#if defined(CONF_AUTOUPDATE)
		int State = Updater()->GetCurrentState();
		bool NeedUpdate = str_comp(Client()->LatestVersion(), "0");
		if(State == IUpdater::CLEAN && NeedUpdate)
		{
			GotNewsOrUpdate = true;
		}
#endif

		GotNewsOrUpdate |= (bool)g_Config.m_UiUnreadNews;

		static CButtonContainer s_StartButton;
		if(Browser)
		{
			TextRender()->SetRenderFlags(0);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			EroBg::DrawLogo(Graphics(), Button.x + 14, Button.y, 24);
			CUIRect Title = Button;
			Title.VSplitLeft(30, nullptr, &Title);
			Ui()->DoLabel(&Title, "EroClient", std::min(16.f, Title.w / 5), TEXTALIGN_ML);
			if(Ui()->DoButtonLogic(&s_StartButton, 0, &Button, BUTTONFLAG_LEFT))
				m_ShowStart = true;
		}
		else if(IconTab(&s_StartButton, GotNewsOrUpdate || ActivePage == PAGE_NEWS ? FontIcon::NEWSPAPER : FontIcon::HOUSE, ActivePage == PAGE_NEWS, GotNewsOrUpdate))
		{
			m_ShowStart = true;
		}
		GameClient()->m_Tooltips.DoToolTip(&s_StartButton, &Button, Localize("Main menu"));

		const float BrowserButtonWidth = Browser ? std::min(102.f, (Box.w - 11) / (3.f + ServerBrowser()->FavoriteCommunities().size())) : Slot;
		if(Browser)
			Box.VSplitLeft(10.0f, nullptr, &Box);
		Box.VSplitLeft(BrowserButtonWidth, &Button, &Box);
		static CButtonContainer s_InternetButton;
		if(Browser ? EroBrowserStyle::Tab(Ui(), &s_InternetButton, Localize("Internet"), ActivePage == PAGE_INTERNET, &Button, Palette, 14) :
			IconTab(&s_InternetButton, FontIcon::EARTH_AMERICAS, ActivePage == PAGE_INTERNET))
		{
			NewPage = PAGE_INTERNET;
		}
		GameClient()->m_Tooltips.DoToolTip(&s_InternetButton, &Button, Localize("Internet"));

		Box.VSplitLeft(BrowserButtonWidth, &Button, &Box);
		static CButtonContainer s_LanButton;
		if(Browser ? EroBrowserStyle::Tab(Ui(), &s_LanButton, Localize("LAN"), ActivePage == PAGE_LAN, &Button, Palette, 14) :
			IconTab(&s_LanButton, FontIcon::NETWORK_WIRED, ActivePage == PAGE_LAN))
		{
			NewPage = PAGE_LAN;
		}
		GameClient()->m_Tooltips.DoToolTip(&s_LanButton, &Button, Localize("LAN"));

		Box.VSplitLeft(BrowserButtonWidth, &Button, &Box);
		static CButtonContainer s_FavoritesButton;
		if(Browser ? EroBrowserStyle::Tab(Ui(), &s_FavoritesButton, Localize("Favorites"), ActivePage == PAGE_FAVORITES, &Button, Palette, 14) :
			IconTab(&s_FavoritesButton, FontIcon::STAR, ActivePage == PAGE_FAVORITES))
		{
			NewPage = PAGE_FAVORITES;
		}
		GameClient()->m_Tooltips.DoToolTip(&s_FavoritesButton, &Button, Localize("Favorites"));

		const int MaxPage = PAGE_FAVORITES + ServerBrowser()->FavoriteCommunities().size();
		if(
			!Ui()->IsPopupOpen() &&
			CLineInput::GetActiveInput() == nullptr &&
			(g_Config.m_UiPage >= PAGE_INTERNET && g_Config.m_UiPage <= MaxPage) &&
			(m_MenuPage >= PAGE_INTERNET && m_MenuPage <= PAGE_FAVORITE_COMMUNITY_5))
		{
			if(Input()->KeyPress(KEY_RIGHT))
			{
				NewPage = g_Config.m_UiPage + 1;
				if(NewPage > MaxPage)
					NewPage = PAGE_INTERNET;
			}
			if(Input()->KeyPress(KEY_LEFT))
			{
				NewPage = g_Config.m_UiPage - 1;
				if(NewPage < PAGE_INTERNET)
					NewPage = MaxPage;
			}
		}

		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		const float CommunityWidth = std::min(Browser ? BrowserButtonWidth : 58.f, (Box.w - 1) / std::max<size_t>(1, ServerBrowser()->FavoriteCommunities().size()));
		size_t FavoriteCommunityIndex = 0;
		static CButtonContainer s_aFavoriteCommunityButtons[5];
		static_assert(std::size(s_aFavoriteCommunityButtons) == (size_t)PAGE_FAVORITE_COMMUNITY_5 - PAGE_FAVORITE_COMMUNITY_1 + 1);
		static_assert(std::size(s_aFavoriteCommunityButtons) == (size_t)BIT_TAB_FAVORITE_COMMUNITY_5 - BIT_TAB_FAVORITE_COMMUNITY_1 + 1);
		static_assert(std::size(s_aFavoriteCommunityButtons) == (size_t)IServerBrowser::TYPE_FAVORITE_COMMUNITY_5 - IServerBrowser::TYPE_FAVORITE_COMMUNITY_1 + 1);
		for(const CCommunity *pCommunity : ServerBrowser()->FavoriteCommunities())
		{
			Box.VSplitLeft(CommunityWidth, &Button, &Box);
			const int Page = PAGE_FAVORITE_COMMUNITY_1 + FavoriteCommunityIndex;
			const char *pLabel = !str_comp(pCommunity->Id(), "ddnet") ? "DDNet" : !str_comp(pCommunity->Id(), "kog") ? "KoG" : pCommunity->Name();
			if(EroBrowserStyle::Tab(Ui(), &s_aFavoriteCommunityButtons[FavoriteCommunityIndex], pLabel, ActivePage == Page, &Button, Palette, 12))
			{
				if(!Browser)
					EroExperience::Feedback(EroExperience::TAB);
				NewPage = Page;
			}
			GameClient()->m_Tooltips.DoToolTip(&s_aFavoriteCommunityButtons[FavoriteCommunityIndex], &Button, pCommunity->Name());

			++FavoriteCommunityIndex;
			if(FavoriteCommunityIndex >= std::size(s_aFavoriteCommunityButtons))
				break;
		}

		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	}
	else
	{
		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);

		const float NavScale = std::min(1.f, (Box.w - Slot - 5) / 590.f);
		auto OnlineTab = [&](CButtonContainer *pId, const char *pIcon, const char *pLabel, int Page) {
			const bool Active = ActivePage == Page;
			if(Button.w < 80 || TextRender()->TextWidth(12, pLabel) > Button.w - 27)
			{
				GameClient()->m_Tooltips.DoToolTip(pId, &Button, pLabel);
				EroBrowserStyle::DrawNavigationIcon(Ui(), TextRender(), Button, pIcon, Active ? Palette.m_Accent : ColorRGBA(1, 1, 1));
				if(Active)
					CUIRect{Button.x + 4, Button.y + Button.h - 2, Button.w - 8, 2}.Draw(Palette.m_Accent, 0, 0);
				return Ui()->DoButtonLogic(pId, Active, &Button, BUTTONFLAG_LEFT) != 0;
			}
			CUIRect Icon, Label;
			Button.VSplitLeft(24, &Icon, &Label);
			EroBrowserStyle::DrawNavigationIcon(Ui(), TextRender(), Icon, pIcon, Active ? Palette.m_Accent : ColorRGBA(1, 1, 1));
			Ui()->DoLabel(&Label, pLabel, 12, TEXTALIGN_MC);
			if(Active)
				CUIRect{Button.x + 4, Button.y + Button.h - 2, Button.w - 8, 2}.Draw(Palette.m_Accent, 0, 0);
			if(const float Light = EroBrowserStyle::Feedback(Ui(), pId, Button); Light > 0)
				Button.Draw(Palette.m_Accent.WithAlpha(Light * .16f), IGraphics::CORNER_ALL, 4);
			return Ui()->DoButtonLogic(pId, Active, &Button, BUTTONFLAG_LEFT) != 0;
		};
		// online menus
		Box.VSplitLeft(90.0f * NavScale, &Button, &Box);
		static CButtonContainer s_GameButton;
		if(OnlineTab(&s_GameButton, EroBrowserStyle::Game, Localize("Game"), PAGE_GAME))
			NewPage = PAGE_GAME;

		Box.VSplitLeft(90.0f * NavScale, &Button, &Box);
		static CButtonContainer s_PlayersButton;
		if(OnlineTab(&s_PlayersButton, EroBrowserStyle::Players, Localize("Players"), PAGE_PLAYERS))
			NewPage = PAGE_PLAYERS;

		Box.VSplitLeft(130.0f * NavScale, &Button, &Box);
		static CButtonContainer s_ServerInfoButton;
		if(OnlineTab(&s_ServerInfoButton, EroBrowserStyle::Info, Localize("Server info"), PAGE_SERVER_INFO))
			NewPage = PAGE_SERVER_INFO;

		Box.VSplitLeft(90.0f * NavScale, &Button, &Box);
		static CButtonContainer s_NetworkButton;
		if(OnlineTab(&s_NetworkButton, FontIcon::EARTH_AMERICAS, Localize("Browser"), PAGE_NETWORK))
			NewPage = PAGE_NETWORK;

		if(GameClient()->m_GameInfo.m_Race)
		{
			Box.VSplitLeft(90.0f * NavScale, &Button, &Box);
			static CButtonContainer s_GhostButton;
			if(OnlineTab(&s_GhostButton, EroBrowserStyle::Ghost, Localize("Ghost"), PAGE_GHOST))
				NewPage = PAGE_GHOST;
		}

		Box.VSplitLeft(100.0f * NavScale, &Button, &Box);
		Box.VSplitLeft(4.0f, nullptr, &Box);
		static CButtonContainer s_CallVoteButton;
		if(OnlineTab(&s_CallVoteButton, EroBrowserStyle::Vote, Localize("Call vote"), PAGE_CALLVOTE))
		{
			NewPage = PAGE_CALLVOTE;
			m_ControlPageOpening = true;
		}

		if(Box.w >= Slot)
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);

			Box.VSplitRight(Slot, &Box, &Button);
			static CButtonContainer s_DemoButton;
			if(IconTab(&s_DemoButton, FontIcon::CLAPPERBOARD, ActivePage == PAGE_DEMOS))
			{
				NewPage = PAGE_DEMOS;
			}
			GameClient()->m_Tooltips.DoToolTip(&s_DemoButton, &Button, Localize("Demos"));


			TextRender()->SetRenderFlags(0);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
	}

	if(NewPage != -1)
	{
		if(ClientState != IClient::STATE_OFFLINE && NewPage != PAGE_SETTINGS && NewPage != PAGE_DEMOS && NewPage != PAGE_ERO_MARKET)
			EroExperience::Feedback(EroExperience::TAB);
		if(ClientState == IClient::STATE_OFFLINE)
			SetMenuPage(NewPage);
		else
			m_GamePage = NewPage;
	}
}

static int FlowButton(CMenus *pMenus, CButtonContainer *pId, const char *pText, const CUIRect *pRect, bool Primary = false)
{
	const auto Fill = Primary ? EroBrowserStyle::Palette().m_Accent.WithAlpha(.62f) : EroThemes::Secondary().WithAlpha(.96f);
	return pMenus->DoButton_Menu(pId, pText, 0, pRect, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, .18f, Fill);
}

static void FlowProgress(CUIRect Rail, float Fraction, ColorRGBA Accent)
{
	Rail.Draw(ColorRGBA(1, 1, 1, .15f), IGraphics::CORNER_ALL, Rail.h / 2);
	Rail.w *= std::clamp(Fraction, 0.f, 1.f);
	if(Rail.w > 0)
		Rail.Draw(Accent, IGraphics::CORNER_ALL, std::min(Rail.h, Rail.w) / 2);
}

static CUIRect FlowPanel(CUIRect Screen, float Width, float Height)
{
	Screen.VMargin(std::max(8.f, (Screen.w - Width) / 2), &Screen);
	Screen.HMargin(std::max(8.f, (Screen.h - Height) / 2), &Screen);
	return Screen;
}

static CUIRect FlowConnectionBox(CUIRect Screen, IGraphics *pGraphics, double Age)
{
	const auto Theme = EroBrowserStyle::Palette();
	const float Reveal = EroMotion::Enter(Age, .18f);
	CUIRect Box = FlowPanel(Screen, 432, 238);
	Box.Draw(Theme.m_Back.WithAlpha(.91f + .07f * Reveal), IGraphics::CORNER_ALL, 10);
	Box.DrawOutline(Theme.m_Accent.WithAlpha(.32f));
	EroBg::DrawLogo(pGraphics, Box.x + Box.w * .5f, Box.y - 34, 27);
	Box.Margin(16, &Box);
	CUIRect Rail{Box.x, Box.y + 31, Box.w, 2};
	Rail.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 1);
	const float Phase = g_Config.m_EroTransitions ? .5f + .5f * std::sin(float(Age) * 3.f) : .5f;
	Rail.x += (Rail.w - 54) * Phase;
	Rail.w = 54;
	Rail.Draw(Theme.m_Accent, IGraphics::CORNER_ALL, 1);
	return Box;
}

void CMenus::RenderLoadingDirect(const char *pCaption, const char *pContent, std::optional<float> Progress)
{
	// TODO: not supported right now due to separate render thread

	// make sure that we don't render for each little thing we load
	// because that will slow down loading if we have vsync
	// make sure we otherwise update the progressbar if we have one for a smoother animation
	const std::chrono::nanoseconds Now = time_get_nanoseconds();

	/* Limit FPS to something reasonable. Ideally the values would just be stored and the rendering would be on a **consistent** timer with 60Hz
	 * Waiting for calls of this function makes the rendering stutter, which you can notice with the background
	 */
	int RefreshRate = g_Config.m_GfxVsync || !Progress.has_value() ? 60 : (in_range(g_Config.m_GfxRefreshRate, 1, 300) ? g_Config.m_GfxRefreshRate : 300);
	if(RefreshRate > 0 && Now - m_LoadingState.m_LastRender < std::chrono::nanoseconds(1s) / RefreshRate)
		return;

	// need up date this here to get correct
	ms_GuiColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_UiColor, true));

	Ui()->MapScreen();

	m_LoadingState.m_LastRender = Now;
	const CUIRect Screen = *Ui()->Screen();
	Graphics()->TextureClear();
	const auto Theme = EroBrowserStyle::Palette();
	Screen.Draw(Theme.m_Back, 0, 0);
	const float W = std::min(376.f, Screen.w - 36);
	const float X = Screen.x + (Screen.w - W) / 2;
	const float Y = Screen.y + Screen.h / 2;
	static const auto Start = Now;
	const float ProgressLogo = g_Config.m_EroTransitions ? std::clamp(std::chrono::duration<float>(Now - Start).count() / .24f, 0.f, 1.f) : 1.f;
	const float Size = 88 - 12 * (1 - ProgressLogo) * (1 - ProgressLogo);
	EroBg::DrawLogo(Graphics(), X + 66, Y - 43 - Size / 2, Size);
	CUIRect Name{X + 128, Y - 80, W - 128, 55};
	Ui()->DoLabel(&Name, "EroClient", 47, TEXTALIGN_ML);
	SLabelProperties Props;
	Props.SetColor(Theme.m_Text.WithAlpha(.78f));
	Props.m_EllipsisAtEnd = true;
	CUIRect Status{Name.x, Y - 24, Name.w, 26};
	Props.m_MaxWidth = Status.w;
	Ui()->DoLabel(&Status, pCaption, 19, TEXTALIGN_ML, Props);
	CUIRect Detail{X, Y + 12, W, 20};
	Props.m_MaxWidth = W;
	if(pContent && pContent[0])
		Ui()->DoLabel(&Detail, pContent, 14, TEXTALIGN_MC, Props);
	if(Progress)
		FlowProgress({X, Y + 46, W, 6}, *Progress, Theme.m_Accent);
	CUIRect Version{Screen.x + Screen.w - 182, Screen.y + Screen.h - 38, 162, 20};
	Ui()->DoLabel(&Version, CLIENT_RELEASE_VERSION, 14, TEXTALIGN_MR, Props);

	Graphics()->SetColor(1.0, 1.0, 1.0, 1.0);

	Client()->UpdateAndSwap();
}

void CMenus::RenderLoading(const char *pCaption, const char *pContent, int IncreaseCounter)
{
	// does not support multithreading

	const int CurLoadRenderCount = m_LoadingState.m_Current;
	m_LoadingState.m_Current += IncreaseCounter;
	dbg_assert(m_LoadingState.m_Current <= m_LoadingState.m_Total, "Invalid progress for RenderLoading");
	RenderLoadingDirect(pCaption, pContent, m_LoadingState.m_Total > 0 ? std::make_optional(CurLoadRenderCount / (float)m_LoadingState.m_Total) : std::nullopt);
}

void CMenus::FinishLoading()
{
	m_LoadingState.m_Current = 0;
	m_LoadingState.m_Total = 0;
}

void CMenus::RenderNews(CUIRect MainView)
{
	GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_NEWS);

	g_Config.m_UiUnreadNews = false;

	MainView.Draw(ms_ColorTabbarActive, IGraphics::CORNER_B, 10.0f);

	MainView.HSplitTop(10.0f, nullptr, &MainView);
	MainView.VSplitLeft(15.0f, nullptr, &MainView);

	CUIRect Label;

	const char *pStr = Client()->News();
	char aLine[256];
	while((pStr = str_next_token(pStr, "\n", aLine, sizeof(aLine))))
	{
		const int Len = str_length(aLine);
		if(Len > 0 && aLine[0] == '|' && aLine[Len - 1] == '|')
		{
			MainView.HSplitTop(30.0f, &Label, &MainView);
			aLine[Len - 1] = '\0';
			Ui()->DoLabel(&Label, aLine + 1, 20.0f, TEXTALIGN_ML);
		}
		else
		{
			MainView.HSplitTop(20.0f, &Label, &MainView);
			Ui()->DoLabel(&Label, aLine, 15.f, TEXTALIGN_ML);
		}
	}
}

void CMenus::OnInterfacesInit(CGameClient *pClient)
{
	CComponentInterfaces::OnInterfacesInit(pClient);
	m_MenusIngameTouchControls.OnInterfacesInit(pClient);
	m_MenusSettingsControls.OnInterfacesInit(pClient);
	m_MenusStart.OnInterfacesInit(pClient);
	m_CommunityIcons.OnInterfacesInit(pClient);
}

#if defined(CONF_FAMILY_WINDOWS)
namespace EroUpdates { void Launch(bool Manual); }
#endif

void CMenus::OnInit()
{
#if defined(CONF_FAMILY_WINDOWS)
	EroUpdates::Launch(false);
#endif
	EroBg::Init(GameClient());
	if(g_Config.m_ClShowWelcome)
	{
		m_Popup = POPUP_LANGUAGE;
		m_CreateDefaultFavoriteCommunities = true;
	}

	if(g_Config.m_UiPage >= PAGE_FAVORITE_COMMUNITY_1 && g_Config.m_UiPage <= PAGE_FAVORITE_COMMUNITY_5 &&
		(size_t)(g_Config.m_UiPage - PAGE_FAVORITE_COMMUNITY_1) >= ServerBrowser()->FavoriteCommunities().size())
	{
		// Reset page to internet when there is no favorite community for this page.
		g_Config.m_UiPage = PAGE_INTERNET;
	}

	if(g_Config.m_ClSkipStartMenu)
	{
		m_ShowStart = false;
	}
	m_MenuPage = g_Config.m_UiPage;

	m_RefreshButton.Init(Ui(), -1);
	m_ConnectButton.Init(Ui(), -1);

	Console()->Chain("disconnect", [](IConsole::IResult *pResult, void *pUser, IConsole::FCommandCallback pfnCallback, void *pData) {
		auto *pMenus = static_cast<CMenus *>(pUser);
		if(!pMenus->ProtectRun())
		{
			pfnCallback(pResult, pData);
			return;
		}
		if(pMenus->m_Popup == POPUP_NONE)
		{
			pMenus->SetActive(true);
			pMenus->PopupConfirm(Localize("Disconnect"), Localize("Are you sure that you want to disconnect?"),
				Localize("Yes"), Localize("No"), &CMenus::PopupConfirmDisconnect);
		}
	}, this);
	Console()->Chain("add_favorite", ConchainFavoritesUpdate, this);
	Console()->Chain("remove_favorite", ConchainFavoritesUpdate, this);
	Console()->Chain("add_friend", ConchainFriendlistUpdate, this);
	Console()->Chain("remove_friend", ConchainFriendlistUpdate, this);

	Console()->Chain("add_excluded_community", ConchainCommunitiesUpdate, this);
	Console()->Chain("remove_excluded_community", ConchainCommunitiesUpdate, this);
	Console()->Chain("add_excluded_country", ConchainCommunitiesUpdate, this);
	Console()->Chain("remove_excluded_country", ConchainCommunitiesUpdate, this);
	Console()->Chain("add_excluded_type", ConchainCommunitiesUpdate, this);
	Console()->Chain("remove_excluded_type", ConchainCommunitiesUpdate, this);

	Console()->Chain("ui_page", ConchainUiPageUpdate, this);

	Console()->Chain("snd_enable", ConchainUpdateMusicState, this);
	Console()->Chain("snd_enable_music", ConchainUpdateMusicState, this);
	Console()->Chain("cl_background_entities", ConchainBackgroundEntities, this);

	Console()->Chain("cl_assets_entities", ConchainAssetsEntities, this);
	Console()->Chain("cl_asset_game", ConchainAssetGame, this);
	Console()->Chain("cl_asset_emoticons", ConchainAssetEmoticons, this);
	Console()->Chain("cl_asset_particles", ConchainAssetParticles, this);
	Console()->Chain("cl_asset_hud", ConchainAssetHud, this);
	Console()->Chain("cl_asset_extras", ConchainAssetExtras, this);

	Console()->Chain("demo_play", ConchainDemoPlay, this);
	Console()->Chain("demo_speed", ConchainDemoSpeed, this);

	m_TextureBlob = Graphics()->LoadTexture("blob.png", IStorage::TYPE_ALL);

	// setup load amount
	m_LoadingState.m_Current = 0;
	m_LoadingState.m_Total = g_pData->m_NumImages + GameClient()->ComponentCount();
	if(!g_Config.m_ClThreadsoundloading)
		m_LoadingState.m_Total += g_pData->m_NumSounds;

	m_IsInit = true;

	// load menu images
	m_vMenuImages.clear();
	Storage()->ListDirectory(IStorage::TYPE_ALL, "menuimages", MenuImageScan, this);

	m_CommunityIcons.Load();

	// Quad for the direction arrows above the player
	m_DirectionQuadContainerIndex = Graphics()->CreateQuadContainer(false);
	Graphics()->QuadContainerAddSprite(m_DirectionQuadContainerIndex, 0.f, 0.f, 22.f);
	Graphics()->QuadContainerUpload(m_DirectionQuadContainerIndex);
}

void CMenus::ConchainBackgroundEntities(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData)
{
	pfnCallback(pResult, pCallbackUserData);
	if(pResult->NumArguments())
	{
		CMenus *pSelf = (CMenus *)pUserData;
		if(str_comp(g_Config.m_ClBackgroundEntities, pSelf->GameClient()->m_Background.MapName()) != 0)
			pSelf->GameClient()->m_Background.LoadBackground();
	}
}

void CMenus::ConchainUpdateMusicState(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData)
{
	pfnCallback(pResult, pCallbackUserData);
	auto *pSelf = (CMenus *)pUserData;
	if(pResult->NumArguments())
		pSelf->UpdateMusicState();
}

void CMenus::UpdateMusicState()
{
	const bool ShouldPlay = Client()->State() == IClient::STATE_OFFLINE && g_Config.m_SndEnable && g_Config.m_SndMusic;
	if(ShouldPlay && !GameClient()->m_Sounds.IsPlaying(SOUND_MENU))
		GameClient()->m_Sounds.Enqueue(CSounds::CHN_MUSIC, SOUND_MENU);
	else if(!ShouldPlay && GameClient()->m_Sounds.IsPlaying(SOUND_MENU))
		GameClient()->m_Sounds.Stop(SOUND_MENU);
	if(!ShouldPlay)
		GameClient()->m_MapSounds.StopAll();
}

void CMenus::PopupMessage(const char *pTitle, const char *pMessage, const char *pButtonLabel, int NextPopup, FPopupButtonCallback pfnButtonCallback)
{
	if(m_Popup == POPUP_NONE && NextPopup == POPUP_NONE && pfnButtonCallback == &CMenus::DefaultButtonCallback &&
		!str_comp(pButtonLabel, Localize("Ok")) && str_length(pMessage) < 100 && !str_find(pMessage, "\n") &&
		(!str_comp(pTitle, Localize("Error")) || !str_comp(pTitle, Localize("Info")) || !str_comp(pTitle, Localize("Success"))))
	{
		if(EroFriends::Notify(pMessage, !str_comp(pTitle, Localize("Error")) ? EroFriends::ERROR_NOTICE :
			!str_comp(pTitle, Localize("Success")) ? EroFriends::SUCCESS_NOTICE : EroFriends::INFO_NOTICE))
			EroExperience::Feedback(EroExperience::NOTICE);
		return;
	}
	EroExperience::Feedback(EroExperience::NOTICE);
	// reset active item
	Ui()->SetActiveItem(nullptr);

	str_copy(m_aPopupTitle, pTitle);
	str_copy(m_aPopupMessage, pMessage);
	str_copy(m_aPopupButtons[BUTTON_CONFIRM].m_aLabel, pButtonLabel);
	m_aPopupButtons[BUTTON_CONFIRM].m_NextPopup = NextPopup;
	m_aPopupButtons[BUTTON_CONFIRM].m_pfnCallback = pfnButtonCallback;
	m_Popup = POPUP_MESSAGE;
}

void CMenus::PopupConfirm(const char *pTitle, const char *pMessage, const char *pConfirmButtonLabel, const char *pCancelButtonLabel,
	FPopupButtonCallback pfnConfirmButtonCallback, int ConfirmNextPopup, FPopupButtonCallback pfnCancelButtonCallback, int CancelNextPopup)
{
	EroExperience::Feedback(EroExperience::TAB);
	// reset active item
	Ui()->SetActiveItem(nullptr);

	str_copy(m_aPopupTitle, pTitle);
	str_copy(m_aPopupMessage, pMessage);
	str_copy(m_aPopupButtons[BUTTON_CONFIRM].m_aLabel, pConfirmButtonLabel);
	m_aPopupButtons[BUTTON_CONFIRM].m_NextPopup = ConfirmNextPopup;
	m_aPopupButtons[BUTTON_CONFIRM].m_pfnCallback = pfnConfirmButtonCallback;
	str_copy(m_aPopupButtons[BUTTON_CANCEL].m_aLabel, pCancelButtonLabel);
	m_aPopupButtons[BUTTON_CANCEL].m_NextPopup = CancelNextPopup;
	m_aPopupButtons[BUTTON_CANCEL].m_pfnCallback = pfnCancelButtonCallback;
	m_Popup = POPUP_CONFIRM;
}

void CMenus::PopupWarning(const char *pTopic, const char *pBody, const char *pButton, std::chrono::nanoseconds Duration)
{
	// no multiline support for console
	std::string BodyStr = pBody;
	std::replace(BodyStr.begin(), BodyStr.end(), '\n', ' ');
	log_warn("client", "%s: %s", pTopic, BodyStr.c_str());
	if(Duration > 0s && m_Popup == POPUP_NONE && BodyStr.size() + str_length(pTopic) < 110)
	{
		if(EroFriends::Notify(pTopic, EroFriends::WARNING_NOTICE, BodyStr.c_str()))
			EroExperience::Feedback(EroExperience::WARNING);
		return;
	}
	EroExperience::Feedback(EroExperience::WARNING);

	Ui()->SetActiveItem(nullptr);

	str_copy(m_aMessageTopic, pTopic);
	str_copy(m_aMessageBody, pBody);
	str_copy(m_aMessageButton, pButton);
	m_Popup = POPUP_WARNING;
	SetActive(true);

	m_PopupWarningDuration = Duration;
	m_PopupWarningLastTime = time_get_nanoseconds();
}

bool CMenus::CanDisplayWarning() const
{
	return m_Popup == POPUP_NONE;
}

void CMenus::Render()
{
	Ui()->MapScreen();
	Ui()->SetMouseSlow(false);

	auto &Bench = EroLab::Bench;
	if(Bench.m_Active)
	{
		auto *pGr = Kernel()->RequestInterface<IEngineGraphics>();
		if(Client()->State() != IClient::STATE_OFFLINE || m_Popup != POPUP_NONE ||
			!pGr || !pGr->WindowActive() || pGr->ScreenWidth() != Bench.m_Width ||
			pGr->ScreenHeight() != Bench.m_Height || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		{
			Bench.Cancel();
			return;
		}
		Bench.Frame(EroLab::Clock());
		if(!Bench.m_Active)
			return;

		// Fixed UI scene. Same number of primitives and labels on every pass.
		const auto Theme = EroThemes::Current();
		CUIRect Screen = *Ui()->Screen();
		Screen.Draw(Theme.m_Back, 0, 0);
		const float W = std::min(Screen.w - 50, 720.f);
		CUIRect Content{Screen.x + (Screen.w - W) / 2, Screen.y + Screen.h / 2 - 206, W, 412};
		auto Old = TextRender()->GetTextColor();
		TextRender()->TextColor(Theme.m_Text);
		CUIRect Row;
		Content.HSplitTop(44, &Row, &Content);
		char aTitle[128];
		str_format(aTitle, sizeof(aTitle), "Ero Benchmark    /    UI 01     %d / 3     %s", Bench.m_Done + 1,
			Bench.m_Seconds < 2 ? Localize("Warm-up") : Localize("Measuring"));
		Ui()->DoLabel(&Row, aTitle, 18, TEXTALIGN_MC);
		for(int i = 0; i < 32; ++i)
		{
			const float Width = W / 4;
			CUIRect Tile{Content.x + i % 4 * Width, Content.y + i / 4 * 39, Width - 5, 34};
			Tile.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 5);
			Tile.VMargin(10, &Tile);
			char aNumber[8];
			str_format(aNumber, sizeof(aNumber), "%02d", i + 1);
			Tile.VSplitLeft(24, &Row, &Tile);
			Ui()->DoLabel(&Row, aNumber, 12, TEXTALIGN_ML);
			const float Pitch = Tile.w / 20;
			IGraphics::CQuadItem aBars[20];
			for(int j = 0; j < 20; ++j)
			{
				const float Height = 3 + (i * 13 + j * 7 + i * j) % 20;
				aBars[j] = IGraphics::CQuadItem(Tile.x + j * Pitch, Tile.y + 28 - Height, Pitch - 1, Height);
			}
			pGr->TextureClear();
			pGr->QuadsBegin();
			pGr->SetColor(Theme.m_Accent.WithAlpha(.55f + .1f * (i % 4)));
			pGr->QuadsDrawTL(aBars, 20);
			pGr->QuadsEnd();
		}
		Content.HSplitBottom(40, nullptr, &Row);
		CUIRect{Row.x, Row.y, Row.w * float((Bench.m_Done * 10 + Bench.m_Seconds) / 30), 3}.Draw(Theme.m_Accent, 0, 0);
		Ui()->DoLabel(&Row, Localize("Esc to cancel"), 12, TEXTALIGN_MC);
		TextRender()->TextColor(Old);
		return;
	}

	static int s_Frame = 0;
	if(s_Frame == 0)
	{
		RefreshBrowserTab(true);
		s_Frame++;
	}
	else if(s_Frame == 1)
	{
		UpdateMusicState();
		s_Frame++;
	}
	else
	{
		m_CommunityIcons.Update();
	}

	// Initially add DDNet as favorite community and select its tab.
	// This must be delayed until the DDNet info is available.
	if(m_CreateDefaultFavoriteCommunities &&
		ServerBrowser()->DDNetInfoAvailable())
	{
		m_CreateDefaultFavoriteCommunities = false;
		if(ServerBrowser()->Community(IServerBrowser::COMMUNITY_DDNET) != nullptr)
		{
			ServerBrowser()->FavoriteCommunitiesFilter().Clear();
			ServerBrowser()->FavoriteCommunitiesFilter().Add(IServerBrowser::COMMUNITY_DDNET);
			SetMenuPage(PAGE_FAVORITE_COMMUNITY_1);
			ServerBrowser()->Refresh(IServerBrowser::TYPE_FAVORITE_COMMUNITY_1);
		}
	}
	if(m_JoinTutorial.m_Queued && m_Popup == POPUP_NONE)
	{
		const char *pAddr = ServerBrowser()->GetTutorialServer();
		if(pAddr)
		{
			Client()->Connect(pAddr);
		}
		else
		{
			m_Popup = POPUP_JOIN_TUTORIAL;
		}
		m_JoinTutorial.m_Queued = false;
	}

	// Determine the client state once before rendering because it can change
	// while rendering which causes frames with broken user interface.
	const IClient::EClientState ClientState = Client()->State();

	if(ClientState == IClient::STATE_ONLINE || ClientState == IClient::STATE_DEMOPLAYBACK)
	{
		ms_ColorTabbarInactive = ms_ColorTabbarInactiveIngame;
		ms_ColorTabbarActive = ms_ColorTabbarActiveIngame;
		ms_ColorTabbarHover = ms_ColorTabbarHoverIngame;
	}
	else
	{
		if(ClientState == IClient::STATE_OFFLINE && !EroBg::Fullscreen)
			EroBg::Tick(GameClient());
		const bool Launcher = ClientState == IClient::STATE_OFFLINE && (m_ShowStart || EroBg::Fullscreen) && m_Popup == POPUP_NONE;
		if(!Launcher)
			Ui()->Screen()->Draw(EroThemes::Current().m_Back, 0, 0);
		else if(g_Config.m_EroHomeScene == 6 && !GameClient()->m_MenuBackground.Render())
			RenderBackground();
		ms_ColorTabbarInactive = ms_ColorTabbarInactiveOutgame;
		ms_ColorTabbarActive = ms_ColorTabbarActiveOutgame;
		ms_ColorTabbarHover = ms_ColorTabbarHoverOutgame;
	}

	CUIRect Screen = *Ui()->Screen();
	if(Client()->State() != IClient::STATE_DEMOPLAYBACK || m_Popup != POPUP_NONE)
	{
		Screen.Margin(10.0f, &Screen);
	}

	const bool Home = ClientState == IClient::STATE_OFFLINE && m_ShowStart && !EroBg::Fullscreen && m_Popup == POPUP_NONE;
	if(Home && !m_HomeVisible)
		m_MenuOpened = EroMotion::Now();
	m_HomeVisible = Home;
	if(m_LastDialog != int(m_Popup))
	{
		m_LastDialog = int(m_Popup);
		m_DialogOpened = EroMotion::Now();
	}

	if(EroBg::Fullscreen)
	{
		if(m_Popup == POPUP_NONE && (ClientState == IClient::STATE_OFFLINE || ClientState == IClient::STATE_ONLINE))
		{
			m_MenusStart.RenderStartMenu(Screen);
			return;
		}
		EroBg::Fullscreen = false;
	}
	switch(ClientState)
	{
	case IClient::STATE_QUITTING:
	case IClient::STATE_RESTARTING:
		// Render nothing except menu background. This should not happen for more than one frame.
		return;

	case IClient::STATE_CONNECTING:
		RenderPopupConnecting(Screen);
		break;

	case IClient::STATE_LOADING:
		RenderPopupLoading(Screen);
		break;

	case IClient::STATE_OFFLINE:
		if(m_Popup != POPUP_NONE)
		{
			RenderPopupFullscreen(Screen);
		}
		else if(m_ShowStart)
		{
			m_MenusStart.RenderStartMenu(Screen, EroMotion::Now() - m_MenuOpened);
		}
		else
		{
			CUIRect TabBar, MainView;
			Screen.HSplitTop(24.0f, &TabBar, &MainView);

			if(m_MenuPage == PAGE_NEWS)
			{
				RenderNews(MainView);
			}
			else if(m_MenuPage >= PAGE_INTERNET && m_MenuPage <= PAGE_FAVORITE_COMMUNITY_5)
			{
				RenderServerbrowser(MainView);
			}
			else if(m_MenuPage == PAGE_DEMOS)
			{
				RenderDemoBrowser(MainView);
			}
			else if(m_MenuPage == PAGE_ERO_MARKET)
				EroMarketRender(GameClient(), Http(), MainView);
			else if(m_MenuPage == PAGE_SETTINGS)
			{
				RenderSettings(MainView);
			}
			else
			{
				dbg_assert_failed("Invalid m_MenuPage: %d", m_MenuPage);
			}

			RenderMenubar(TabBar, ClientState);
		}
		break;

	case IClient::STATE_ONLINE:
		if(m_Popup != POPUP_NONE)
		{
			RenderPopupFullscreen(Screen);
		}
		else
		{
			CUIRect TabBar, MainView;
			Screen.HSplitTop(24.0f, &TabBar, &MainView);

			if(m_GamePage == PAGE_GAME)
			{
				RenderGame(MainView);
				RenderIngameHint();
			}
			else if(m_GamePage == PAGE_PLAYERS)
			{
				RenderPlayers(MainView);
			}
			else if(m_GamePage == PAGE_SERVER_INFO)
			{
				RenderServerInfo(MainView);
			}
			else if(m_GamePage == PAGE_NETWORK)
			{
				RenderInGameNetwork(MainView);
			}
			else if(m_GamePage == PAGE_GHOST)
			{
				RenderGhost(MainView);
			}
			else if(m_GamePage == PAGE_CALLVOTE)
			{
				RenderServerControl(MainView);
			}
			else if(m_GamePage == PAGE_DEMOS)
			{
				RenderDemoBrowser(MainView);
			}
			else if(m_GamePage == PAGE_ERO_MARKET)
				EroMarketRender(GameClient(), Http(), MainView);
			else if(m_GamePage == PAGE_SETTINGS)
			{
				RenderSettings(MainView);
			}
			else
			{
				dbg_assert_failed("Invalid m_GamePage: %d", m_GamePage);
			}

			static EroBrowserStyle::CPageFade s_GameFade;
			s_GameFade.Draw(MainView, unsigned(m_GamePage) + 1, .16f);
			RenderMenubar(TabBar, ClientState);
		}
		break;

	case IClient::STATE_DEMOPLAYBACK:
		if(m_Popup != POPUP_NONE)
		{
			RenderPopupFullscreen(Screen);
		}
		else
		{
			RenderDemoPlayer(Screen);
		}
		break;
	}

	Ui()->RenderPopupMenus();

	// Prevent UI elements from being hovered while a key reader is active
	if(GameClient()->m_KeyBinder.IsActive())
	{
		Ui()->SetHotItem(nullptr);
	}

	// Handle this escape hotkey after popup menus
	if(!m_ShowStart && ClientState == IClient::STATE_OFFLINE && Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
	{
		m_ShowStart = true;
	}
}

static void ConnectFeedback(CGameClient *G, int Sound);
namespace EroWait
{
	// No automatic retry until documented approval for the target server.
	constexpr bool Approved = false;
	static char s_aAddress[256];
	static int64_t s_Next;
	static bool s_Retrying;
	static bool Full(IClient *pClient)
	{
		const char *pReason = pClient->ErrorString();
		return Approved && pReason && (!str_comp_nocase(pReason, "Server is full") || !str_comp_nocase(pReason, "Server is full.")) &&
			pClient->ConnectAddressString()[0] && str_length(pClient->ConnectAddressString()) < (int)sizeof(s_aAddress) && pClient->ReconnectTime() <= 0;
	}
}

void CMenus::RenderPopupFullscreen(CUIRect Screen)
{
	static bool s_MigrationDone = false;
	if(m_Popup == POPUP_FIRST_LAUNCH && !s_MigrationDone && Client()->State() == IClient::STATE_OFFLINE)
	{
		s_MigrationDone = EroMigration::Draw(GameClient(), Screen, true);
		return;
	}
	char aBuf[1536];
	const char *pTitle = "";
	const char *pExtraText = "";
	const char *pButtonText = "";
	bool TopAlign = false;

	const auto Theme = EroBrowserStyle::Palette();
	const ColorRGBA BgColor = EroThemes::Current().m_Panel.WithAlpha(.96f);
	if(m_Popup == POPUP_MESSAGE || m_Popup == POPUP_CONFIRM)
	{
		pTitle = m_aPopupTitle;
		pExtraText = m_aPopupMessage;
		TopAlign = true;
	}
	else if(m_Popup == POPUP_DISCONNECTED)
	{
		pTitle = Localize("Disconnected");
		pExtraText = Client()->ErrorString();
		pButtonText = Localize("Ok");
		if(EroWait::s_Next && EroWait::Full(Client()) && !str_comp(EroWait::s_aAddress, Client()->ConnectAddressString()))
		{
			const auto Left = EroWait::s_Next - time_get();
			str_format(aBuf, sizeof(aBuf), Localize("Server full · retry in %d s"), int(std::max<int64_t>(0, Left + time_freq() - 1) / time_freq()));
			pExtraText = aBuf;
			pButtonText = Localize("Cancel");
		}
		else if(Client()->ReconnectTime() > 0)
		{
			int64_t Left = std::max<int64_t>(0, Client()->ReconnectTime() - time_get());
			char aRetry[128];
			str_format(aRetry, sizeof(aRetry), Localize("Retry %d/%d in %d s"), EroConnect::Attempts + 1, g_Config.m_EroRetryLimit, int((Left + time_freq() - 1) / time_freq()));
			str_format(aBuf, sizeof(aBuf), "%s\n%s", Client()->ErrorString(), aRetry);
			pExtraText = aBuf;
			TopAlign = true;
			pButtonText = Localize("Abort");
		}
	}
	else if(m_Popup == POPUP_RENAME_DEMO)
	{
		dbg_assert(m_DemolistSelectedIndex >= 0, "m_DemolistSelectedIndex invalid for POPUP_RENAME_DEMO");
		pTitle = m_vpFilteredDemos[m_DemolistSelectedIndex]->m_IsDir ? Localize("Rename folder") : Localize("Rename demo");
	}
#if defined(CONF_VIDEORECORDER)
	else if(m_Popup == POPUP_RENDER_DEMO)
	{
		pTitle = Localize("Render demo");
	}
	else if(m_Popup == POPUP_RENDER_DONE)
	{
		pTitle = Localize("Render complete");
	}
#endif
	else if(m_Popup == POPUP_PASSWORD)
	{
		pTitle = Localize("Password incorrect");
		pButtonText = Localize("Try again");
	}
	else if(m_Popup == POPUP_RESTART)
	{
		pTitle = Localize("Restart");
		pExtraText = Localize("Are you sure that you want to restart?");
	}
	else if(m_Popup == POPUP_QUIT)
	{
		pTitle = Localize("Quit");
		pExtraText = Localize("Are you sure that you want to quit?");
	}
	else if(m_Popup == POPUP_FIRST_LAUNCH)
	{
		pTitle = Localize("Welcome to DDNet");
		str_format(aBuf, sizeof(aBuf), "%s\n\n%s\n\n%s\n\n%s",
			Localize("DDraceNetwork is a cooperative online game where the goal is for you and your group of tees to reach the finish line of the map. As a newcomer you should start on Novice servers, which host the easiest maps. Consider the ping to choose a server close to you."),
			Localize("Use k key to kill (restart), q to pause and watch other players. See settings for other key binds."),
			Localize("It's recommended that you check the settings to adjust them to your liking before joining a server."),
			Localize("Please enter your nickname below."));
		pExtraText = aBuf;
		pButtonText = Localize("Ok");
		TopAlign = true;
	}
	else if(m_Popup == POPUP_JOIN_TUTORIAL)
	{
		pTitle = Localize("Joining Tutorial server");
	}
	else if(m_Popup == POPUP_POINTS)
	{
		pTitle = Localize("Existing Player");
		if(Client()->InfoState() == IClient::EInfoState::SUCCESS && Client()->Points() > 50)
		{
			str_format(aBuf, sizeof(aBuf), Localize("Your nickname '%s' is already used (%d points). Do you still want to use it?"), Client()->PlayerName(), Client()->Points());
			pExtraText = aBuf;
			TopAlign = true;
		}
		else
		{
			pExtraText = Localize("Checking for existing player with your name");
		}
	}
	else if(m_Popup == POPUP_WARNING)
	{
		pTitle = m_aMessageTopic;
		pExtraText = m_aMessageBody;
		pButtonText = m_aMessageButton;
		TopAlign = true;
	}
	else if(m_Popup == POPUP_SAVE_SKIN)
	{
		pTitle = Localize("Save skin");
		pExtraText = Localize("Are you sure you want to save your skin? If a skin with this name already exists, it will be replaced.");
	}

	CUIRect Box, Part;
	const bool Compact = m_Popup == POPUP_QUIT || m_Popup == POPUP_RESTART || m_Popup == POPUP_MESSAGE || m_Popup == POPUP_CONFIRM || m_Popup == POPUP_WARNING || m_Popup == POPUP_DISCONNECTED;
	Box = Screen;
	if(Compact)
		Box = FlowPanel(Screen, 510, str_length(pExtraText) > 280 ? 440 : 260);
	else if(m_Popup != POPUP_FIRST_LAUNCH)
		Box = FlowPanel(Screen, std::clamp(Screen.w - 300, 480.f, 800.f), Screen.h - 300);

	// Scale only the dialog surface. Child controls retain their layout and focus.
	const float Phase = EroMotion::Enter(EroMotion::Now() - m_DialogOpened, .20f, 0, true);
	CUIRect Surface = Box;
	if(m_Popup != POPUP_FIRST_LAUNCH)
		Box.Margin((Compact ? 3.f : 2.f) * (1 - Phase), &Surface);
	Surface.Draw(BgColor.WithAlpha(BgColor.a * (.65f + .35f * std::min(1.f, Phase))), IGraphics::CORNER_ALL, 6);
	if(Compact)
	{
		const bool Alert = m_Popup == POPUP_WARNING || m_Popup == POPUP_DISCONNECTED;
		CUIRect Icon{Box.x + 6, Box.y + 20, 22, 24};
		const auto Old = TextRender()->GetTextColor();
		TextRender()->TextColor(Alert ? ColorRGBA(0xffb668u) : Theme.m_Accent);
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		Ui()->DoLabel(&Icon, Alert ? FontIcon::TRIANGLE_EXCLAMATION : FontIcon::INFO, 13, TEXTALIGN_MC);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		TextRender()->TextColor(Old);
	}

	// Title
	{
		CUIRect Title;
		Box.HSplitTop(20.0f, nullptr, &Box);
		Box.HSplitTop(24.0f, &Title, &Box);
		Box.HSplitTop(20.0f, nullptr, &Box);
		Title.VMargin(Compact ? 28.f : 20.f, &Title);

		const float TitleFontSize = Compact ? 19.f : 22.f;
		if(TextRender()->TextWidth(TitleFontSize, pTitle) > Title.w)
			Ui()->DoLabel(&Title, pTitle, TitleFontSize, TEXTALIGN_ML, {.m_MaxWidth = Title.w});
		else
			Ui()->DoLabel(&Title, pTitle, TitleFontSize, TEXTALIGN_MC);
	}

	// Extra text (optional)
	if(m_Popup != POPUP_JOIN_TUTORIAL)
	{
		CUIRect ExtraText;
		Box.HSplitTop(24.0f, &ExtraText, &Box);
		ExtraText.VMargin(20.0f, &ExtraText);
		if(pExtraText[0] != '\0')
		{
			const float ExtraTextFontSize = Compact ? (str_length(pExtraText) > 800 ? 11.f : 14.f) : 16.f;

			if(TopAlign || m_Popup == POPUP_DISCONNECTED)
				Ui()->DoLabel(&ExtraText, pExtraText, ExtraTextFontSize, TEXTALIGN_TL, {.m_MaxWidth = ExtraText.w});
			else if(TextRender()->TextWidth(ExtraTextFontSize, pExtraText) > ExtraText.w)
				Ui()->DoLabel(&ExtraText, pExtraText, ExtraTextFontSize, TEXTALIGN_ML, {.m_MaxWidth = ExtraText.w});
			else
				Ui()->DoLabel(&ExtraText, pExtraText, ExtraTextFontSize, TEXTALIGN_MC);
		}
	}

	if(m_Popup == POPUP_MESSAGE || m_Popup == POPUP_CONFIRM)
	{
		CUIRect ButtonBar;
		Box.HSplitBottom(20.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &ButtonBar);
		ButtonBar.VMargin(m_Popup == POPUP_MESSAGE ? (ButtonBar.w - 148) / 2 : 38.f, &ButtonBar);

		if(m_Popup == POPUP_MESSAGE)
		{
			static CButtonContainer s_ButtonConfirm;
			if(FlowButton(this, &s_ButtonConfirm, m_aPopupButtons[BUTTON_CONFIRM].m_aLabel, &ButtonBar, true) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
			{
				m_Popup = m_aPopupButtons[BUTTON_CONFIRM].m_NextPopup;
				(this->*m_aPopupButtons[BUTTON_CONFIRM].m_pfnCallback)();
			}
		}
		else if(m_Popup == POPUP_CONFIRM)
		{
			CUIRect CancelButton, ConfirmButton;
			ButtonBar.VSplitMid(&CancelButton, &ConfirmButton, 8.f);

			static CButtonContainer s_ButtonCancel;
			if(FlowButton(this, &s_ButtonCancel, m_aPopupButtons[BUTTON_CANCEL].m_aLabel, &CancelButton) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
			{
				m_Popup = m_aPopupButtons[BUTTON_CANCEL].m_NextPopup;
				(this->*m_aPopupButtons[BUTTON_CANCEL].m_pfnCallback)();
			}

			static CButtonContainer s_ButtonConfirm;
			if(m_Popup == POPUP_CONFIRM && (FlowButton(this, &s_ButtonConfirm, m_aPopupButtons[BUTTON_CONFIRM].m_aLabel, &ConfirmButton, true) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER)))
			{
				m_Popup = m_aPopupButtons[BUTTON_CONFIRM].m_NextPopup;
				(this->*m_aPopupButtons[BUTTON_CONFIRM].m_pfnCallback)();
			}
		}
	}
	else if(m_Popup == POPUP_QUIT || m_Popup == POPUP_RESTART)
	{
		CUIRect Yes, No;
		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);

		// additional info
		Box.VMargin(20.f, &Box);
		if(GameClient()->Editor()->HasUnsavedData())
		{
			str_format(aBuf, sizeof(aBuf), "%s\n\n%s", Localize("There's an unsaved map in the editor, you might want to save it."), Localize("Continue anyway?"));
			Ui()->DoLabel(&Box, aBuf, 20.0f, TEXTALIGN_ML, {.m_MaxWidth = Part.w - 20.0f});
		}
		else if(GameClient()->m_TouchControls.HasEditingChanges() || m_MenusIngameTouchControls.UnsavedChanges())
		{
			str_format(aBuf, sizeof(aBuf), "%s\n\n%s", Localize("There's an unsaved change in the touch controls editor, you might want to save it."), Localize("Continue anyway?"));
			Ui()->DoLabel(&Box, aBuf, 20.0f, TEXTALIGN_ML, {.m_MaxWidth = Part.w - 20.0f});
		}

		// buttons
		Part.VMargin(80.0f, &Part);
		Part.VSplitMid(&No, &Yes);
		Yes.VMargin(20.0f, &Yes);
		No.VMargin(20.0f, &No);

		static CButtonContainer s_ButtonAbort;
		if(FlowButton(this, &s_ButtonAbort, Localize("No"), &No) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
			m_Popup = POPUP_NONE;

		static CButtonContainer s_ButtonTryAgain;
		if(FlowButton(this, &s_ButtonTryAgain, Localize("Yes"), &Yes, true) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			if(m_Popup == POPUP_RESTART)
			{
				m_Popup = POPUP_NONE;
				Client()->Restart();
			}
			else
			{
				m_Popup = POPUP_NONE;
				Client()->Quit();
			}
		}
	}
	else if(m_Popup == POPUP_PASSWORD)
	{
		Box.HSplitBottom(20.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &Part);
		Part.VMargin(100.0f, &Part);

		CUIRect TryAgain, Abort;
		Part.VSplitMid(&Abort, &TryAgain, 40.0f);

		static CButtonContainer s_ButtonAbort;
		if(FlowButton(this, &s_ButtonAbort, Localize("Abort"), &Abort) ||
			Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		{
			m_Popup = POPUP_NONE;
		}

		char aAddr[NETADDR_MAXSTRSIZE];
		net_addr_str(&Client()->ServerAddress(), aAddr, sizeof(aAddr), true);

		static CButtonContainer s_ButtonTryAgain;
		if(FlowButton(this, &s_ButtonTryAgain, Localize("Try again"), &TryAgain, true) ||
			Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			Client()->Connect(aAddr, g_Config.m_Password);
		}

		Box.VMargin(60.0f, &Box);
		Box.HSplitBottom(32.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &Part);

		CUIRect Label, TextBox;
		Part.VSplitLeft(100.0f, &Label, &TextBox);
		TextBox.VSplitLeft(20.0f, nullptr, &TextBox);
		Ui()->DoLabel(&Label, Localize("Password"), 18.0f, TEXTALIGN_ML);
		Ui()->DoClearableEditBox(&m_PasswordInput, &TextBox, 12.0f);

		Box.HSplitBottom(32.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &Part);

		CUIRect Address;
		Part.VSplitLeft(100.0f, &Label, &Address);
		Address.VSplitLeft(20.0f, nullptr, &Address);
		Ui()->DoLabel(&Label, Localize("Address"), 18.0f, TEXTALIGN_ML);
		Ui()->DoLabel(&Address, aAddr, 18.0f, TEXTALIGN_ML);

		const CServerBrowser::CServerEntry *pEntry = ServerBrowser()->Find(Client()->ServerAddress());
		if(pEntry != nullptr && pEntry->m_GotInfo)
		{
			const CCommunity *pCommunity = ServerBrowser()->Community(pEntry->m_Info.m_aCommunityId);
			const CCommunityIcon *pIcon = pCommunity == nullptr ? nullptr : m_CommunityIcons.Find(pCommunity->Id());

			Box.HSplitBottom(32.0f, &Box, nullptr);
			Box.HSplitBottom(24.0f, &Box, &Part);

			CUIRect Name;
			Part.VSplitLeft(100.0f, &Label, &Name);
			Name.VSplitLeft(20.0f, nullptr, &Name);
			if(pIcon != nullptr)
			{
				CUIRect Icon;
				static char s_CommunityTooltipButtonId;
				Name.VSplitLeft(2.5f * Name.h, &Icon, &Name);
				m_CommunityIcons.Render(pIcon, Icon, true);
				Ui()->DoButtonLogic(&s_CommunityTooltipButtonId, 0, &Icon, BUTTONFLAG_NONE);
				GameClient()->m_Tooltips.DoToolTip(&s_CommunityTooltipButtonId, &Icon, pCommunity->Name());
			}

			Ui()->DoLabel(&Label, Localize("Name"), 18.0f, TEXTALIGN_ML);
			Ui()->DoLabel(&Name, pEntry->m_Info.m_aName, 18.0f, TEXTALIGN_ML);
		}
	}
	else if(m_Popup == POPUP_LANGUAGE)
	{
		CUIRect Button;
		Screen.Margin(150.0f, &Box);
		Box.HSplitTop(20.0f, nullptr, &Box);
		Box.HSplitBottom(20.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &Button);
		Box.HSplitBottom(20.0f, &Box, nullptr);
		Box.VMargin(20.0f, &Box);
		const bool Activated = RenderLanguageSelection(Box);
		Button.VMargin(120.0f, &Button);

		static CButtonContainer s_Button;
		if(FlowButton(this, &s_Button, Localize("Ok"), &Button) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER) || Activated)
			m_Popup = POPUP_FIRST_LAUNCH;
	}
	else if(m_Popup == POPUP_RENAME_DEMO)
	{
		CUIRect Label, TextBox, Ok, Abort;

		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);
		Part.VMargin(80.0f, &Part);

		Part.VSplitMid(&Abort, &Ok);

		Ok.VMargin(20.0f, &Ok);
		Abort.VMargin(20.0f, &Abort);

		static CButtonContainer s_ButtonAbort;
		if(FlowButton(this, &s_ButtonAbort, Localize("Abort"), &Abort) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
			m_Popup = POPUP_NONE;

		static CButtonContainer s_ButtonOk;
		if(FlowButton(this, &s_ButtonOk, Localize("Ok"), &Ok, true) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			m_Popup = POPUP_NONE;
			// rename demo
			char aBufOld[IO_MAX_PATH_LENGTH];
			str_format(aBufOld, sizeof(aBufOld), "%s/%s", m_aCurrentDemoFolder, m_vpFilteredDemos[m_DemolistSelectedIndex]->m_aFilename);
			char aBufNew[IO_MAX_PATH_LENGTH];
			str_format(aBufNew, sizeof(aBufNew), "%s/%s", m_aCurrentDemoFolder, m_DemoRenameInput.GetString());
			if(!m_vpFilteredDemos[m_DemolistSelectedIndex]->m_IsDir && !str_endswith(aBufNew, ".demo"))
				str_append(aBufNew, ".demo");

			if(str_comp(aBufOld, aBufNew) == 0)
			{
				// Nothing to rename, also same capitalization
			}
			else if(!str_valid_filename(m_DemoRenameInput.GetString()))
			{
				PopupMessage(Localize("Error"), Localize("This name cannot be used for files and folders"), Localize("Ok"), POPUP_RENAME_DEMO);
			}
			else if(str_utf8_comp_nocase(aBufOld, aBufNew) != 0 && // Allow renaming if it only changes capitalization to support case-insensitive filesystems
				Storage()->FileExists(aBufNew, m_vpFilteredDemos[m_DemolistSelectedIndex]->m_StorageType))
			{
				PopupMessage(Localize("Error"), Localize("A demo with this name already exists"), Localize("Ok"), POPUP_RENAME_DEMO);
			}
			else if(Storage()->FolderExists(aBufNew, m_vpFilteredDemos[m_DemolistSelectedIndex]->m_StorageType))
			{
				PopupMessage(Localize("Error"), Localize("A folder with this name already exists"), Localize("Ok"), POPUP_RENAME_DEMO);
			}
			else if(Storage()->RenameFile(aBufOld, aBufNew, m_vpFilteredDemos[m_DemolistSelectedIndex]->m_StorageType))
			{
				str_copy(m_aCurrentDemoSelectionName, m_DemoRenameInput.GetString());
				if(!m_vpFilteredDemos[m_DemolistSelectedIndex]->m_IsDir)
					fs_split_file_extension(m_DemoRenameInput.GetString(), m_aCurrentDemoSelectionName, sizeof(m_aCurrentDemoSelectionName));
				DemolistPopulate();
				DemolistOnUpdate(false);
			}
			else
			{
				PopupMessage(Localize("Error"), m_vpFilteredDemos[m_DemolistSelectedIndex]->m_IsDir ? Localize("Unable to rename the folder") : Localize("Unable to rename the demo"), Localize("Ok"), POPUP_RENAME_DEMO);
			}
		}

		Box.HSplitBottom(60.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);

		Part.VSplitLeft(60.0f, nullptr, &Label);
		Label.VSplitLeft(120.0f, nullptr, &TextBox);
		TextBox.VSplitLeft(20.0f, nullptr, &TextBox);
		TextBox.VSplitRight(60.0f, &TextBox, nullptr);
		Ui()->DoLabel(&Label, Localize("New name:"), 18.0f, TEXTALIGN_ML);
		Ui()->DoEditBox(&m_DemoRenameInput, &TextBox, 12.0f);
	}
#if defined(CONF_VIDEORECORDER)
	else if(m_Popup == POPUP_RENDER_DEMO)
	{
		CUIRect Row, Ok, Abort;
		Box.VMargin(60.0f, &Box);
		Box.HMargin(20.0f, &Box);
		Box.HSplitBottom(24.0f, &Box, &Row);
		Box.HSplitBottom(40.0f, &Box, nullptr);
		Row.VMargin(40.0f, &Row);
		Row.VSplitMid(&Abort, &Ok, 40.0f);

		static CButtonContainer s_ButtonAbort;
		if(FlowButton(this, &s_ButtonAbort, Localize("Abort"), &Abort) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		{
			m_DemoRenderInput.Clear();
			m_Popup = POPUP_NONE;
		}

		static CButtonContainer s_ButtonOk;
		if(FlowButton(this, &s_ButtonOk, Localize("Ok"), &Ok, true) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			m_Popup = POPUP_NONE;
			// render video
			char aVideoPath[IO_MAX_PATH_LENGTH];
			str_format(aVideoPath, sizeof(aVideoPath), "videos/%s", m_DemoRenderInput.GetString());
			if(!str_endswith(aVideoPath, ".mp4"))
				str_append(aVideoPath, ".mp4");

			if(!str_valid_filename(m_DemoRenderInput.GetString()))
			{
				PopupMessage(Localize("Error"), Localize("This name cannot be used for files and folders"), Localize("Ok"), POPUP_RENDER_DEMO);
			}
			else if(Storage()->FolderExists(aVideoPath, IStorage::TYPE_SAVE))
			{
				PopupMessage(Localize("Error"), Localize("A folder with this name already exists"), Localize("Ok"), POPUP_RENDER_DEMO);
			}
			else if(Storage()->FileExists(aVideoPath, IStorage::TYPE_SAVE))
			{
				char aMessage[128 + IO_MAX_PATH_LENGTH];
				str_format(aMessage, sizeof(aMessage), Localize("File '%s' already exists, do you want to overwrite it?"), m_DemoRenderInput.GetString());
				PopupConfirm(Localize("Replace video"), aMessage, Localize("Yes"), Localize("No"), &CMenus::PopupConfirmDemoReplaceVideo, POPUP_NONE, &CMenus::DefaultButtonCallback, POPUP_RENDER_DEMO);
			}
			else
			{
				PopupConfirmDemoReplaceVideo();
			}
		}

		CUIRect ShowChatCheckbox, UseSoundsCheckbox;
		Box.HSplitBottom(20.0f, &Box, &Row);
		Box.HSplitBottom(10.0f, &Box, nullptr);
		Row.VSplitMid(&ShowChatCheckbox, &UseSoundsCheckbox, 20.0f);

		if(DoButton_CheckBox(&g_Config.m_ClVideoShowChat, Localize("Show chat"), g_Config.m_ClVideoShowChat, &ShowChatCheckbox))
			g_Config.m_ClVideoShowChat ^= 1;

		if(DoButton_CheckBox(&g_Config.m_ClVideoSndEnable, Localize("Use sounds"), g_Config.m_ClVideoSndEnable, &UseSoundsCheckbox))
			g_Config.m_ClVideoSndEnable ^= 1;

		CUIRect ShowHudButton;
		Box.HSplitBottom(20.0f, &Box, &Row);
		Row.VSplitMid(&Row, &ShowHudButton, 20.0f);

		if(DoButton_CheckBox(&g_Config.m_ClVideoShowhud, Localize("Show ingame HUD"), g_Config.m_ClVideoShowhud, &ShowHudButton))
			g_Config.m_ClVideoShowhud ^= 1;

		// slowdown
		CUIRect SlowDownButton;
		Row.VSplitLeft(20.0f, &SlowDownButton, &Row);
		Row.VSplitLeft(5.0f, nullptr, &Row);
		static CButtonContainer s_SlowDownButton;
		if(Ui()->DoButton_FontIcon(&s_SlowDownButton, FontIcon::BACKWARD, 0, &SlowDownButton, BUTTONFLAG_LEFT))
			m_Speed = std::clamp(m_Speed - 1, 0, (int)(std::size(DEMO_SPEEDS) - 1));

		// paused
		CUIRect PausedButton;
		Row.VSplitLeft(20.0f, &PausedButton, &Row);
		Row.VSplitLeft(5.0f, nullptr, &Row);
		static CButtonContainer s_PausedButton;
		if(Ui()->DoButton_FontIcon(&s_PausedButton, FontIcon::PAUSE, 0, &PausedButton, BUTTONFLAG_LEFT))
			m_StartPaused ^= 1;

		// fastforward
		CUIRect FastForwardButton;
		Row.VSplitLeft(20.0f, &FastForwardButton, &Row);
		Row.VSplitLeft(8.0f, nullptr, &Row);
		static CButtonContainer s_FastForwardButton;
		if(Ui()->DoButton_FontIcon(&s_FastForwardButton, FontIcon::FORWARD, 0, &FastForwardButton, BUTTONFLAG_LEFT))
			m_Speed = std::clamp(m_Speed + 1, 0, (int)(std::size(DEMO_SPEEDS) - 1));

		// speed meter
		char aBuffer[128];
		const char *pPaused = m_StartPaused ? Localize("(paused)") : "";
		str_format(aBuffer, sizeof(aBuffer), "%s: ×%g %s", Localize("Speed"), DEMO_SPEEDS[m_Speed], pPaused);
		Ui()->DoLabel(&Row, aBuffer, 12.8f, TEXTALIGN_ML);
		Box.HSplitBottom(16.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &Row);

		CUIRect Label, TextBox;
		Row.VSplitLeft(110.0f, &Label, &TextBox);
		TextBox.VSplitLeft(10.0f, nullptr, &TextBox);
		Ui()->DoLabel(&Label, Localize("Video name:"), 12.8f, TEXTALIGN_ML);
		Ui()->DoEditBox(&m_DemoRenderInput, &TextBox, 12.8f);

		// Warn about disconnect if online
		if(Client()->State() == IClient::STATE_ONLINE)
		{
			Box.HSplitBottom(10.0f, &Box, nullptr);
			Box.HSplitBottom(20.0f, &Box, &Row);
			SLabelProperties LabelProperties;
			LabelProperties.SetColor(ColorRGBA(1.0f, 0.0f, 0.0f));
			Ui()->DoLabel(&Row, Localize("You will be disconnected from the server."), 12.8f, TEXTALIGN_MC, LabelProperties);
		}
	}
	else if(m_Popup == POPUP_RENDER_DONE)
	{
		CUIRect Ok, OpenFolder;

		char aFilePath[IO_MAX_PATH_LENGTH];
		char aSaveFolder[IO_MAX_PATH_LENGTH];
		Storage()->GetCompletePath(IStorage::TYPE_SAVE, "videos", aSaveFolder, sizeof(aSaveFolder));
		str_format(aFilePath, sizeof(aFilePath), "%s/%s.mp4", aSaveFolder, m_DemoRenderInput.GetString());

		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);
		Part.VMargin(80.0f, &Part);

		Part.VSplitMid(&OpenFolder, &Ok);

		Ok.VMargin(20.0f, &Ok);
		OpenFolder.VMargin(20.0f, &OpenFolder);

		static CButtonContainer s_ButtonOpenFolder;
		if(FlowButton(this, &s_ButtonOpenFolder, Localize("Videos directory"), &OpenFolder))
		{
			Client()->ViewFile(aSaveFolder);
		}

		static CButtonContainer s_ButtonOk;
		if(FlowButton(this, &s_ButtonOk, Localize("Ok"), &Ok, true) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			m_Popup = POPUP_NONE;
			m_DemoRenderInput.Clear();
		}

		Box.HSplitBottom(160.f, &Box, &Part);
		Part.VMargin(20.0f, &Part);

		str_format(aBuf, sizeof(aBuf), Localize("Video was saved to '%s'"), aFilePath);

		SLabelProperties MessageProps;
		MessageProps.m_MaxWidth = (int)Part.w;
		Ui()->DoLabel(&Part, aBuf, 18.0f, TEXTALIGN_TL, MessageProps);
	}
#endif
	else if(m_Popup == POPUP_FIRST_LAUNCH)
	{
		CUIRect Label, TextBox, Skip, Join;

		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);
		Part.VMargin(80.0f, &Part);
		Part.VSplitMid(&Skip, &Join);
		Skip.VMargin(20.0f, &Skip);
		Join.VMargin(20.0f, &Join);

		static CButtonContainer s_JoinTutorialButton;
		if(FlowButton(this, &s_JoinTutorialButton, Localize("Join Tutorial Server"), &Join) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			Client()->RequestDDNetInfo();
			m_Popup = g_Config.m_BrIndicateFinished ? POPUP_POINTS : POPUP_NONE;
			JoinTutorial();
		}

		static CButtonContainer s_SkipTutorialButton;
		if(FlowButton(this, &s_SkipTutorialButton, Localize("Skip Tutorial"), &Skip) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		{
			Client()->RequestDDNetInfo();
			m_JoinTutorial.m_Queued = false;
			m_Popup = g_Config.m_BrIndicateFinished ? POPUP_POINTS : POPUP_NONE;
		}

		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);

		Part.VSplitLeft(30.0f, nullptr, &Part);
		str_format(aBuf, sizeof(aBuf), "%s\n(%s)",
			Localize("Show DDNet map finishes in server browser"),
			Localize("transmits your player name to info.ddnet.org"));

		if(DoButton_CheckBox(&g_Config.m_BrIndicateFinished, aBuf, g_Config.m_BrIndicateFinished, &Part))
			g_Config.m_BrIndicateFinished ^= 1;

		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);

		Part.VSplitLeft(60.0f, nullptr, &Label);
		Label.VSplitLeft(100.0f, nullptr, &TextBox);
		TextBox.VSplitLeft(20.0f, nullptr, &TextBox);
		TextBox.VSplitRight(60.0f, &TextBox, nullptr);
		Ui()->DoLabel(&Label, Localize("Nickname"), 16.0f, TEXTALIGN_ML);
		static CLineInput s_PlayerNameInput(g_Config.m_PlayerName, sizeof(g_Config.m_PlayerName));
		s_PlayerNameInput.SetEmptyText(Client()->PlayerName());
		Ui()->DoEditBox(&s_PlayerNameInput, &TextBox, 12.0f);
	}
	else if(m_Popup == POPUP_JOIN_TUTORIAL)
	{
		CUIRect ButtonBar, StatusLabel, ProgressLabel, ProgressIndicator;
		Box.HSplitBottom(20.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &ButtonBar);
		ButtonBar.VMargin(120.0f, &ButtonBar);
		Box.HSplitBottom(20.0f, &StatusLabel, nullptr);
		StatusLabel.VMargin(20.0f, &StatusLabel);
		StatusLabel.HSplitMid(&StatusLabel, &ProgressLabel);
		ProgressLabel.VSplitLeft(50.0f, &ProgressIndicator, &ProgressLabel);

		if(m_JoinTutorial.m_Status == CJoinTutorial::EStatus::REFRESHING)
		{
			if(ServerBrowser()->IsGettingServerlist() ||
				Client()->InfoState() == IClient::EInfoState::LOADING)
			{
				// Still refreshing
			}
			else if(ServerBrowser()->IsServerlistError() ||
				Client()->InfoState() == IClient::EInfoState::ERROR)
			{
				m_JoinTutorial.m_Status = CJoinTutorial::EStatus::SERVER_LIST_ERROR;
			}
			else
			{
				const char *pAddr = ServerBrowser()->GetTutorialServer();
				if(pAddr)
				{
					Client()->Connect(pAddr);
				}
				else
				{
					m_JoinTutorial.m_Status = CJoinTutorial::EStatus::NO_TUTORIAL_AVAILABLE;
				}
			}
		}

		const char *pStatusLabel = nullptr;
		switch(m_JoinTutorial.m_Status)
		{
		case CJoinTutorial::EStatus::REFRESHING:
			pStatusLabel = Localize("Getting server list from master server");
			break;
		case CJoinTutorial::EStatus::SERVER_LIST_ERROR:
			pStatusLabel = Localize("Could not get server list from master server");
			break;
		case CJoinTutorial::EStatus::NO_TUTORIAL_AVAILABLE:
			pStatusLabel = Localize("There are no Tutorial servers available");
			break;
		}
		if(pStatusLabel != nullptr)
		{
			Ui()->DoLabel(&StatusLabel, pStatusLabel, 20.0f, TEXTALIGN_ML);
		}

		const char *pProgressLabel = nullptr;
		bool ProgressDeterminate = true;
		const float LastStateChangeSeconds = std::chrono::duration_cast<std::chrono::duration<float>>(time_get_nanoseconds() - m_JoinTutorial.m_StateChange).count();
		constexpr float RefreshDelay = 5.0f;

		if(m_JoinTutorial.m_Status == CJoinTutorial::EStatus::REFRESHING)
		{
			pProgressLabel = Localize("Please wait…");
			ProgressDeterminate = false;
		}
		else if(!m_JoinTutorial.m_TryRefresh)
		{
			if(!m_JoinTutorial.m_TriedRefresh)
			{
				m_JoinTutorial.m_TryRefresh = true;
				m_JoinTutorial.m_StateChange = time_get_nanoseconds();
			}
			else if(m_JoinTutorial.m_LocalServerState == CJoinTutorial::ELocalServerState::NOT_TRIED)
			{
				m_JoinTutorial.m_LocalServerState = CJoinTutorial::ELocalServerState::TRY;
				m_JoinTutorial.m_StateChange = time_get_nanoseconds();
			}
		}

		if(m_JoinTutorial.m_TryRefresh)
		{
			if(LastStateChangeSeconds >= RefreshDelay)
			{
				// Activate internet tab before joining tutorial to make sure the server info
				// for the tutorial servers is available.
				GameClient()->m_Menus.SetMenuPage(CMenus::PAGE_INTERNET);
				GameClient()->m_Menus.RefreshBrowserTab(true);
				m_JoinTutorial.m_Status = CJoinTutorial::EStatus::REFRESHING;
				m_JoinTutorial.m_TryRefresh = false;
				m_JoinTutorial.m_TriedRefresh = true;
				m_JoinTutorial.m_StateChange = time_get_nanoseconds();
			}
			else
			{
				pProgressLabel = Localize("Retrying…");
			}
		}

		const auto &&ShowFinalErrorMessage = [&]() {
			PopupMessage(Localize("Error joining Tutorial server"), Localize("Could not find a Tutorial server. Check your internet connection."), Localize("Ok"));
		};
		const auto &&RunServer = [&]() {
			char aMotd[256];
			str_copy(aMotd, "sv_motd \"");
			char *pDst = aMotd + str_length(aMotd);
			str_escape(&pDst, Localize("You're playing on a local server because no online Tutorial server could be found.\n\nYour record will only be saved locally."), aMotd + sizeof(aMotd) - 1);
			str_append(aMotd, "\"");
			if(GameClient()->m_LocalServer.RunServer({"sv_register 0", "sv_map Tutorial", aMotd}))
			{
				m_JoinTutorial.m_LocalServerState = CJoinTutorial::ELocalServerState::WAITING_START;
				m_JoinTutorial.m_StateChange = time_get_nanoseconds();
			}
			else
			{
				ShowFinalErrorMessage();
			}
		};
		if(m_JoinTutorial.m_LocalServerState == CJoinTutorial::ELocalServerState::TRY)
		{
			if(LastStateChangeSeconds >= RefreshDelay)
			{
				if(GameClient()->m_LocalServer.IsServerRunning())
				{
					GameClient()->m_LocalServer.KillServer();
					m_JoinTutorial.m_LocalServerState = CJoinTutorial::ELocalServerState::WAITING_STOP;
					m_JoinTutorial.m_StateChange = time_get_nanoseconds();
				}
				else
				{
					RunServer();
				}
			}
			else
			{
				pProgressLabel = Localize("Could not find online Tutorial server.\nStarting and connecting to local server…");
			}
		}
		else if(m_JoinTutorial.m_LocalServerState == CJoinTutorial::ELocalServerState::WAITING_STOP)
		{
			if(LastStateChangeSeconds >= 5.0f)
			{
				ShowFinalErrorMessage();
			}
			else
			{
				if(!GameClient()->m_LocalServer.IsServerRunning())
				{
					RunServer();
				}

				pProgressLabel = Localize("Waiting for local server to stop…");
				ProgressDeterminate = false;
			}
		}
		else if(m_JoinTutorial.m_LocalServerState == CJoinTutorial::ELocalServerState::WAITING_START)
		{
			if(LastStateChangeSeconds >= 5.0f)
			{
				ShowFinalErrorMessage();
			}
			else
			{
				if(LastStateChangeSeconds >= 2.0f &&
					GameClient()->m_LocalServer.IsServerRunning())
				{
					Client()->Connect("localhost");
				}

				pProgressLabel = Localize("Waiting for local server to start…");
				ProgressDeterminate = false;
			}
		}

		if(pProgressLabel != nullptr)
		{
			Ui()->RenderProgressSpinner(ProgressIndicator.Center(), 12.0f, {.m_Progress = ProgressDeterminate ? (LastStateChangeSeconds / RefreshDelay) : -1.0f});
			Ui()->DoLabel(&ProgressLabel, pProgressLabel, 20.0f, TEXTALIGN_ML);
		}

		static CButtonContainer s_Button;
		if(FlowButton(this, &s_Button, Localize("Cancel"), &ButtonBar) ||
			Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE) ||
			Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			m_Popup = POPUP_NONE;
		}
	}
	else if(m_Popup == POPUP_POINTS)
	{
		Box.HSplitBottom(20.0f, &Box, nullptr);
		Box.HSplitBottom(24.0f, &Box, &Part);
		Part.VMargin(120.0f, &Part);

		if(Client()->InfoState() == IClient::EInfoState::SUCCESS && Client()->Points() > 50)
		{
			CUIRect Yes, No;
			Part.VSplitMid(&No, &Yes, 40.0f);
			static CButtonContainer s_ButtonNo;
			if(FlowButton(this, &s_ButtonNo, Localize("No"), &No) ||
				Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
			{
				m_Popup = POPUP_FIRST_LAUNCH;
			}

			static CButtonContainer s_ButtonYes;
			if(FlowButton(this, &s_ButtonYes, Localize("Yes"), &Yes, true) ||
				Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
			{
				m_Popup = POPUP_NONE;
			}
		}
		else
		{
			static CButtonContainer s_Button;
			if(FlowButton(this, &s_Button, Localize("Cancel"), &Part) ||
				Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE) ||
				Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER) ||
				Client()->InfoState() == IClient::EInfoState::SUCCESS)
			{
				m_Popup = POPUP_NONE;
			}
			if(Client()->InfoState() == IClient::EInfoState::ERROR)
			{
				PopupMessage(Localize("Error checking player name"), Localize("Could not check for existing player with your name. Check your internet connection."), Localize("Ok"));
			}
		}
	}
	else if(m_Popup == POPUP_WARNING)
	{
		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);
		Part.VMargin(120.0f, &Part);

		static CButtonContainer s_Button;
		if(FlowButton(this, &s_Button, pButtonText, &Part) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER) || (m_PopupWarningDuration > 0s && time_get_nanoseconds() - m_PopupWarningLastTime >= m_PopupWarningDuration))
		{
			m_Popup = POPUP_NONE;
			SetActive(false);
		}
	}
	else if(m_Popup == POPUP_SAVE_SKIN)
	{
		CUIRect Label, TextBox, Yes, No;

		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);
		Part.VMargin(80.0f, &Part);

		Part.VSplitMid(&No, &Yes);

		Yes.VMargin(20.0f, &Yes);
		No.VMargin(20.0f, &No);

		static CButtonContainer s_ButtonNo;
		if(FlowButton(this, &s_ButtonNo, Localize("No"), &No) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
			m_Popup = POPUP_NONE;

		static CButtonContainer s_ButtonYes;
		if(FlowButton(this, &s_ButtonYes, Localize("Yes"), &Yes, !m_SkinNameInput.IsEmpty()) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			if(!str_valid_filename(m_SkinNameInput.GetString()))
			{
				PopupMessage(Localize("Error"), Localize("This name cannot be used for files and folders"), Localize("Ok"), POPUP_SAVE_SKIN);
			}
			else if(CSkins7::IsSpecialSkin(m_SkinNameInput.GetString()))
			{
				PopupMessage(Localize("Error"), Localize("Unable to save the skin with a reserved name"), Localize("Ok"), POPUP_SAVE_SKIN);
			}
			else if(!GameClient()->m_Skins7.SaveSkinfile(m_SkinNameInput.GetString(), m_Dummy))
			{
				PopupMessage(Localize("Error"), Localize("Unable to save the skin"), Localize("Ok"), POPUP_SAVE_SKIN);
			}
			else
			{
				m_Popup = POPUP_NONE;
				m_SkinList7LastRefreshTime = std::nullopt;
			}
		}

		Box.HSplitBottom(60.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);

		Part.VMargin(60.0f, &Label);
		Label.VSplitLeft(100.0f, &Label, &TextBox);
		TextBox.VSplitLeft(20.0f, nullptr, &TextBox);
		Ui()->DoLabel(&Label, Localize("Name"), 18.0f, TEXTALIGN_ML);
		Ui()->DoClearableEditBox(&m_SkinNameInput, &TextBox, 12.0f);
	}
	else
	{
		Box.HSplitBottom(20.f, &Box, &Part);
		Box.HSplitBottom(24.f, &Box, &Part);
		Part.VMargin(m_Popup == POPUP_DISCONNECTED ? 18.f : 100.f, &Part);

		if(m_Popup == POPUP_DISCONNECTED)
		{
			CUIRect Browser;
			Part.VSplitLeft(Part.w * .31f, &Browser, &Part);
			Part.VSplitLeft(6, nullptr, &Part);
			static CButtonContainer s_Browser;
			if(FlowButton(this, &s_Browser, Localize("Server browser"), &Browser))
			{
				if(Client()->ReconnectTime() > 0)
				{
					Client()->SetReconnectTime(0);
					EroConnect::Reset();
				}
				m_Popup = POPUP_NONE;
				m_ShowStart = false;
				SetMenuPage(g_Config.m_UiPage);
				Ui()->SetActiveItem(nullptr);
				return;
			}
		}
		if(m_Popup == POPUP_DISCONNECTED && EroWait::Full(Client()))
		{
			if(!EroWait::s_Next)
			{
				static CButtonContainer s_Wait;
				CUIRect Wait;
				Part.VSplitMid(&Wait, &Part, 6);
				if(FlowButton(this, &s_Wait, Localize("Wait for a slot"), &Wait, true))
				{
					str_copy(EroWait::s_aAddress, Client()->ConnectAddressString());
					EroWait::s_Next = time_get() + 10 * time_freq();
				}
			}
		}
		else if(m_Popup == POPUP_DISCONNECTED && EroSession::Offer && Client()->ReconnectTime() <= 0)
		{
			CUIRect Return;
			Part.VSplitLeft(Part.w * .68f, &Return, &Part);
			Part.VSplitLeft(6, nullptr, &Part);
			static CButtonContainer s_Return;
			char aReturn[192];
			str_format(aReturn, sizeof(aReturn), "%s · %s", Localize("Reconnect"), EroSession::LastMap);
			if(!EroSession::LastMap[0] || TextRender()->TextWidth(14, aReturn) > Return.w)
				str_copy(aReturn, Localize("Reconnect"));
			if(FlowButton(this, &s_Return, aReturn, &Return, true))
			{
				EroSession::Offer = false;
				m_Popup = POPUP_NONE;
				Client()->Connect(EroSession::Server);
				return;
			}
		}
		static CButtonContainer s_Button;
		if(FlowButton(this, &s_Button, pButtonText, &Part) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE) || Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER))
		{
			EroWait::s_Next = 0;
			if(m_Popup == POPUP_DISCONNECTED && Client()->ReconnectTime() > 0)
			{
				Client()->SetReconnectTime(0);
				EroConnect::Reset();
				ConnectFeedback(GameClient(), SOUND_CHAT_SERVER);
			}
			m_Popup = POPUP_NONE;
		}
	}

	if(m_Popup == POPUP_NONE)
		Ui()->SetActiveItem(nullptr);
}

void CMenus::RenderPopupConnecting(CUIRect Screen)
{
	const float FontSize = 15.f;
	CUIRect Box = FlowConnectionBox(Screen, Graphics(), double(time_get() - Client()->StateStartTime()) / time_freq()), Label;
	Box.HSplitTop(24.0f, &Label, &Box);
	char Status[128];
	str_format(Status, sizeof(Status), Localize("Retry %d/%d"), EroConnect::Attempts, g_Config.m_EroRetryLimit);
	Ui()->DoLabel(&Label, EroConnect::Attempts ? Status : Localize("Connecting to"), 20, TEXTALIGN_MC);

	Box.HSplitTop(18, nullptr, &Box);
	Box.HSplitTop(24, &Label, &Box);
	SLabelProperties Props;
	Props.m_MaxWidth = Label.w;
	Props.m_EllipsisAtEnd = true;
	const auto &Info = Client()->ServerInfo();
	if(Info.m_aName[0])
	{
		Ui()->DoLabel(&Label, Info.m_aName, FontSize, TEXTALIGN_MC, Props);
		Box.HSplitTop(20, &Label, &Box);
	}
	Ui()->DoLabel(&Label, Client()->ConnectAddressString(), FontSize, TEXTALIGN_MC, Props);

	if(time_get() - Client()->StateStartTime() > time_freq())
	{
		const char *pConnectivityLabel = "";
		switch(Client()->UdpConnectivity(Client()->ConnectNetTypes()))
		{
		case IClient::CONNECTIVITY_UNKNOWN:
			break;
		case IClient::CONNECTIVITY_CHECKING:
			pConnectivityLabel = Localize("Trying to determine UDP connectivity…");
			break;
		case IClient::CONNECTIVITY_UNREACHABLE:
			pConnectivityLabel = Localize("UDP seems to be filtered.");
			break;
		case IClient::CONNECTIVITY_DIFFERING_UDP_TCP_IP_ADDRESSES:
			pConnectivityLabel = Localize("UDP and TCP IP addresses seem to be different. Try disabling VPN, proxy or network accelerators.");
			break;
		case IClient::CONNECTIVITY_REACHABLE:
			pConnectivityLabel = Localize("No answer from server yet.");
			break;
		}
		if(pConnectivityLabel[0] != '\0')
		{
			Box.HSplitTop(20.0f, nullptr, &Box);
			Box.HSplitTop(24.0f, &Label, &Box);
			SLabelProperties ConnectivityLabelProps;
			ConnectivityLabelProps.m_MaxWidth = Label.w;
			if(TextRender()->TextWidth(FontSize, pConnectivityLabel) > Label.w)
				Ui()->DoLabel(&Label, pConnectivityLabel, FontSize, TEXTALIGN_ML, ConnectivityLabelProps);
			else
				Ui()->DoLabel(&Label, pConnectivityLabel, FontSize, TEXTALIGN_MC);
		}
	}

	CUIRect Button;
	Box.HSplitBottom(24.0f, &Box, &Button);
	Button.VMargin((Button.w - 152) / 2, &Button);

	static CButtonContainer s_Button;
	if(FlowButton(this, &s_Button, Localize("Abort"), &Button) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
	{
		ConnectFeedback(GameClient(), SOUND_CHAT_SERVER);
		Client()->Disconnect();
		Ui()->SetActiveItem(nullptr);
		RefreshBrowserTab(true);
	}
}

void CMenus::RenderPopupLoading(CUIRect Screen)
{
	char aTitle[256];
	char aLabel1[128];
	char aLabel2[128] = "";
	const int Total = Client()->MapDownloadTotalsize();
	const int Amount = std::max(0, Client()->MapDownloadAmount());
	const bool Download = Total > 0 || Client()->MapDownloadName()[0];
	if(Download)
	{
		const int64_t Now = time_get();
		if(!m_DownloadLastCheckTime || Amount < m_DownloadLastCheckSize)
		{
			m_DownloadLastCheckSize = Amount;
			m_DownloadLastCheckTime = Now;
			m_DownloadSpeed = -1.f;
		}
		const int64_t Elapsed = Now - m_DownloadLastCheckTime;
		if(Elapsed >= time_freq() / 2 && Elapsed > 0)
		{
			m_DownloadSpeed = (Amount - m_DownloadLastCheckSize) * (double(time_freq()) / Elapsed);
			m_DownloadLastCheckTime = Now;
			m_DownloadLastCheckSize = Amount;
		}
		str_copy(aTitle, Localize("Downloading map"));
		if(Client()->MapDownloadName()[0])
		{
			str_append(aTitle, " · ");
			str_append(aTitle, Client()->MapDownloadName());
		}
		if(Total > 0)
			str_format(aLabel1, sizeof(aLabel1), Localize("%.1f / %.1f KiB"), Amount / 1024., Total / 1024.);
		else
			str_format(aLabel1, sizeof(aLabel1), Localize("%.2f KiB"), Amount / 1024.);
		if(m_DownloadSpeed >= 0)
			str_format(aLabel2, sizeof(aLabel2), Localize("%.1f KiB/s"), m_DownloadSpeed / 1024.);
		if(m_DownloadSpeed > 0 && Total > Amount)
		{
			const int Seconds = int(std::ceil(std::min(2147483646., (Total - Amount) / double(m_DownloadSpeed))));
			char aTime[64];
			if(Seconds >= 60)
				str_format(aTime, sizeof(aTime), Seconds < 120 ? Localize("%i minute left") : Localize("%i minutes left"), Seconds / 60);
			else
				str_format(aTime, sizeof(aTime), Seconds == 1 ? Localize("%i second left") : Localize("%i seconds left"), Seconds);
			str_append(aLabel2, " · ");
			str_append(aLabel2, aTime);
		}
	}
	else
	{
		m_DownloadLastCheckTime = 0;
		str_copy(aTitle, Localize("Connected"));
		switch(Client()->LoadingStateDetail())
		{
		case IClient::LOADING_STATE_DETAIL_INITIAL:
			str_copy(aLabel1, Localize("Getting game info"));
			break;
		case IClient::LOADING_STATE_DETAIL_LOADING_MAP:
			str_copy(aLabel1, Localize("Loading map file from storage"));
			break;
		case IClient::LOADING_STATE_DETAIL_LOADING_DEMO:
			str_copy(aLabel1, Localize("Loading demo file from storage"));
			break;
		case IClient::LOADING_STATE_DETAIL_SENDING_READY:
			str_copy(aLabel1, Localize("Requesting to join the game"));
			break;
		case IClient::LOADING_STATE_DETAIL_GETTING_READY:
			str_copy(aLabel1, Localize("Sending initial client info"));
			break;
		default:
			dbg_assert_failed("Invalid loading state %d for RenderPopupLoading", static_cast<int>(Client()->LoadingStateDetail()));
		}
		aLabel2[0] = '\0';
	}

	CUIRect Box = FlowConnectionBox(Screen, Graphics(), double(time_get() - Client()->StateStartTime()) / time_freq()), Label;
	const auto &Info = Client()->ServerInfo();
	SLabelProperties Props;
	Props.m_MaxWidth = Box.w;
	Props.m_EllipsisAtEnd = true;
	Box.HSplitTop(24, &Label, &Box);
	Ui()->DoLabel(&Label, aTitle, 19, TEXTALIGN_MC, Props);
	Box.HSplitTop(18, nullptr, &Box);
	Box.HSplitTop(22, &Label, &Box);
	Ui()->DoLabel(&Label, Info.m_aName[0] ? Info.m_aName : Client()->ConnectAddressString(), 15, TEXTALIGN_MC, Props);
	if(!Download && Info.m_aMap[0])
	{
		Box.HSplitTop(20, &Label, &Box);
		Ui()->DoLabel(&Label, Info.m_aMap, 14, TEXTALIGN_MC, Props);
	}
	Box.HSplitTop(24, &Label, &Box);
	Ui()->DoLabel(&Label, aLabel1, 14, TEXTALIGN_MC, Props);
	if(aLabel2[0])
	{
		Box.HSplitTop(22, &Label, &Box);
		Ui()->DoLabel(&Label, aLabel2, 13, TEXTALIGN_MC, Props);
	}
	if(Total > 0)
		FlowProgress({Box.x + 16, Label.y + 52, Box.w - 32, 5}, float(Amount) / Total, EroBrowserStyle::Palette().m_Accent);

	CUIRect Button;
	Box.HSplitBottom(24.0f, &Box, &Button);
	Button.VMargin((Button.w - 152) / 2, &Button);

	static CButtonContainer s_Button;
	if(FlowButton(this, &s_Button, Localize("Abort"), &Button) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
	{
		ConnectFeedback(GameClient(), SOUND_CHAT_SERVER);
		Client()->Disconnect();
		Ui()->SetActiveItem(nullptr);
		RefreshBrowserTab(true);
	}
}

#if defined(CONF_VIDEORECORDER)
void CMenus::PopupConfirmDemoReplaceVideo()
{
	char aBuf[IO_MAX_PATH_LENGTH];
	str_format(aBuf, sizeof(aBuf), "%s/%s.demo", m_aCurrentDemoFolder, m_aCurrentDemoSelectionName);
	char aVideoName[IO_MAX_PATH_LENGTH];
	str_copy(aVideoName, m_DemoRenderInput.GetString());
	const char *pError = Client()->DemoPlayer_Render(aBuf, m_DemolistStorageType, aVideoName, m_Speed, m_StartPaused);
	m_Speed = DEMO_SPEED_INDEX_DEFAULT;
	m_StartPaused = false;
	m_LastPauseChange = -1.0f;
	m_LastSpeedChange = -1.0f;
	if(pError)
	{
		m_DemoRenderInput.Clear();
		PopupMessage(Localize("Error loading demo"), pError, Localize("Ok"));
	}
}
#endif

void CMenus::SetActive(bool Active)
{
	if(!Active)
		m_CameraEditor = false;
	if(!Active && EroWidgets::Editing)
		EroWidgets::Suspend();
	if(Active != m_MenuActive)
	{
		m_MenuOpened = EroMotion::Now();
		m_LastDialog = -1;
		m_HomeVisible = false;
		EroExperience::Feedback(Active ? EroExperience::TAB : EroExperience::BACK);
		Ui()->SetHotItem(nullptr);
		Ui()->SetActiveItem(nullptr);
	}
	m_MenuActive = Active;
	if(!m_MenuActive)
	{
		if(m_NeedSendinfo)
		{
			GameClient()->SendInfo(false);
			m_NeedSendinfo = false;
		}

		if(m_NeedSendDummyinfo)
		{
			GameClient()->SendDummyInfo(false);
			m_NeedSendDummyinfo = false;
		}

		if(Client()->State() == IClient::STATE_ONLINE)
		{
			GameClient()->OnRelease();
		}
	}
	else if(Client()->State() == IClient::STATE_DEMOPLAYBACK)
	{
		GameClient()->OnRelease();
	}
}

void CMenus::AcceptDisplay()
{
	m_DisplayTrial = {};
}

void CMenus::RevertDisplay()
{
	if(!m_DisplayTrial.m_Deadline)
		return;
	g_Config.m_GfxScreenWidth = m_DisplayTrial.m_Width;
	g_Config.m_GfxScreenHeight = m_DisplayTrial.m_Height;
	g_Config.m_GfxScreenRefreshRate = m_DisplayTrial.m_Refresh;
	m_DisplayTrial = {};
	Graphics()->ResizeToScreen();
}

void CMenus::ResumeHud()
{
	if(Client()->State() == IClient::STATE_ONLINE)
		EroWidgets::RestoreDraft();
}

void CMenus::OnShutdown()
{
	RevertDisplay();
	ClearMapPreviews();
	EroMarketShutdown(GameClient());
	EroBg::Shutdown(GameClient());
	m_CommunityIcons.Shutdown();
}

bool CMenus::OnCursorMove(float x, float y, IInput::ECursorType CursorType)
{
	if(!m_MenuActive)
		return false;

	Ui()->ConvertMouseMove(&x, &y, CursorType);
	Ui()->OnCursorMove(x, y);

	return true;
}

bool CMenus::OnInput(const IInput::CEvent &Event)
{
	if(Event.m_Key == KEY_ESCAPE && (Event.m_Flags & IInput::FLAG_REPEAT))
		return true;
	// Escape key is always handled to activate/deactivate menu
	if((Event.m_Flags & IInput::FLAG_PRESS && Event.m_Key == KEY_ESCAPE) || IsActive())
	{
		Ui()->OnInput(Event);
		return true;
	}
	return false;
}

static void ConnectFeedback(CGameClient *G, int Sound)
{
	if(g_Config.m_EroConnectSounds)
		EroExperience::Cue(G, Sound, true);
}
void EroBrowserRememberServer(IClient *pClient, IStorage *pStorage);

void CMenus::OnStateChange(int NewState, int OldState)
{
	if(NewState != IClient::STATE_ONLINE)
		m_CameraEditor = false;
	if(NewState != IClient::STATE_ONLINE && EroWidgets::Editing)
		EroWidgets::Suspend();
	if(NewState == IClient::STATE_OFFLINE)
	{
		EroWidgets::Mention = -10;
		EroWidgets::Sender[0] = 0;
		if(EroConnect::TimeoutNotice && OldState == IClient::STATE_ONLINE && g_Config.m_EroTimeoutAlert)
			Client()->Notify("EroClient", Localize("Connection timed out"));
		EroConnect::TimeoutNotice = false;
	}
	if(EroWait::Approved && EroWait::s_Next)
	{
		const bool Same = !str_comp(EroWait::s_aAddress, Client()->ConnectAddressString());
		if(NewState == IClient::STATE_OFFLINE && Same && OldState == IClient::STATE_CONNECTING && EroWait::Full(Client()))
			EroWait::s_Next = time_get() + 10 * time_freq();
		else if(NewState != IClient::STATE_CONNECTING || !Same || !EroWait::s_Retrying)
			EroWait::s_Next = 0;
		EroWait::s_Retrying = false;
	}
	EroBg::Fullscreen = false;
	if(NewState == IClient::STATE_CONNECTING)
		ConnectFeedback(GameClient(), SOUND_CHAT_CLIENT);
	if(NewState == IClient::STATE_ONLINE && OldState != NewState)
		ConnectFeedback(GameClient(), SOUND_CHAT_SERVER);
	if(NewState == IClient::STATE_OFFLINE && Client()->ErrorString()[0])
		ConnectFeedback(GameClient(), SOUND_CHAT_HIGHLIGHT);
	if((NewState == IClient::STATE_ONLINE || OldState == IClient::STATE_ONLINE) && OldState != NewState)
		EroBrowserRememberServer(Client(),Storage());
	// reset active item
	Ui()->SetActiveItem(nullptr);

	if(OldState == IClient::STATE_ONLINE || OldState == IClient::STATE_OFFLINE)
		TextRender()->DeleteTextContainer(m_MotdTextContainerIndex);

	if(NewState == IClient::STATE_OFFLINE)
	{
		if(OldState >= IClient::STATE_CONNECTING && OldState < IClient::STATE_QUITTING)
			UpdateMusicState();
		m_Popup = POPUP_NONE;
		if(Client()->ErrorString() && Client()->ErrorString()[0] != 0)
		{
			if(str_find(Client()->ErrorString(), "password"))
			{
				m_Popup = POPUP_PASSWORD;
				m_PasswordInput.SelectAll();
				Ui()->SetActiveItem(&m_PasswordInput);
			}
			else
			{
				m_Popup = POPUP_DISCONNECTED;
			}
		}
	}
	else if(NewState == IClient::STATE_LOADING)
	{
		m_DownloadLastCheckTime = 0;
		m_DownloadLastCheckSize = 0;
		m_DownloadSpeed = -1.f;
	}
	else if(NewState == IClient::STATE_ONLINE || NewState == IClient::STATE_DEMOPLAYBACK)
	{
		if(m_Popup != POPUP_WARNING)
		{
			m_Popup = POPUP_NONE;
			SetActive(false);
		}
	}
}

void CMenus::OnWindowResize()
{
	TextRender()->DeleteTextContainer(m_MotdTextContainerIndex);
}

// The menu retains its input context, but the game remains the background.
static void DrawChatSample(CGameClient *pGame, CUIRect Box, const EroWidgets::CLayout &D)
{
	const EroType::CScope FontScope(EroType::CHAT);
	using namespace EroWidgets;
	const auto &P = EroChat::Preview;
	const auto Theme = EroThemes::Current();
	auto *pText = pGame->TextRender();
	const auto Old = pText->GetTextColor();
	const auto Outline = pText->GetTextOutlineColor();
	const auto Fill = Tint(D.Color, Theme.m_Panel);
	const float Font = D.Scale;
	const float Height = Font * 1.2f;
	const float FieldH = 3 * Font + 8;
	float Y = Box.y + Box.h - FieldH - 2;
	pGame->Ui()->ClipEnable(&Box);
	CUIRect Field{Box.x, Y, Box.w, FieldH};
	Field.Draw(Fill.WithAlpha(P.m_Input * .01f), IGraphics::CORNER_ALL, std::min(float(P.m_Radius), FieldH / 2));
	pText->TextColor(Theme.m_Text);
	pText->Text(Field.x + 8, Y + 4, Font * 4 / 3, Localize("All: Ready?"));
	Y -= 2;
	const char *apNames[] = {"Iris: ", "kuseqw: ", "ASPO: "};
	const char *apLines[] = {Localize("Let's go!"), Localize("Iris, nice save!"), Localize("Ready?")};
	const float Age = std::fmod(EroMotion::Now(), P.m_Hold + P.m_Fade * .1f + .25f);
	for(int i = 0; i < P.m_Limit && Y > Box.y; ++i)
	{
		Y -= Height;
		const float Fade = i == 2 ? EroChat::Fade(Age, P.m_Hold, P.m_Fade) : 1.f;
		const float Alpha = D.Opacity * .01f * Fade;
		if(D.Style)
			CUIRect{Box.x + 8, Y, Box.w - 16, Height}.Draw(Fill.WithAlpha(P.m_Panel * .01f * Fade), IGraphics::CORNER_ALL, D.Style == 1 ? std::min(Height / 2, float(P.m_Radius)) : 0.f);
		float X = Box.x + 12;
		auto Print = [&](const char *pLine, ColorRGBA Color) {
			auto Edge = Tint(P.m_Stroke, Outline).WithMultipliedAlpha(P.m_Outline ? Alpha : 0.f);
			pText->TextOutlineColor(Edge);
			pText->TextColor(Edge);
			EroChat::Stroke(P.m_Outline, 1.f, [&](float Dx, float Dy) { pText->Text(X + Dx, Y + Dy, Font, pLine); });
			pText->TextColor(Color.WithAlpha(Alpha));
			pText->Text(X, Y, Font, pLine);
			X += pText->TextWidth(Font, pLine);
		};
		Print(apNames[i % 3], Tint(P.m_Nick, ColorRGBA(.83f, .83f, .83f, 1)));
		const bool Mention = i % 3 == 1;
		Print(apLines[i % 3], Tint(Mention ? P.m_Mention : P.m_Body, color_cast<ColorRGBA>(ColorHSLA(Mention ? g_Config.m_ClMessageHighlightColor : g_Config.m_ClMessageColor))));
		Y -= P.m_Gap;
	}
	pText->TextColor(Old);
	pText->TextOutlineColor(Outline);
	pGame->Ui()->ClipDisable();
}

static void RenderHudEditor(CGameClient *pGame)
{
	using namespace EroWidgets;
	auto *pUi = pGame->Ui();
	pUi->MapScreen();
	const CUIRect Screen = *pUi->Screen();
	const auto Theme = EroThemes::Current();
	const auto Accent = Theme.m_Accent;
	const auto Old = pGame->TextRender()->GetTextColor();
	static CButtonContainer s_aButtons[56];
	static int s_Edges = 0;
	static CUIRect s_Start;
	auto &P = EroChat::Preview;
	static vec2 s_Grab;
	static bool s_Right = false;
	CUIRect Panel{s_Right ? Screen.w - 306 : 14.f, (Screen.h - 414) / 2, 292, 414};
	if(Selected == 13)
	{
		Panel.h = EroChat::Advanced ? 560 : 304;
		Panel.y = (Screen.h - Panel.h) / 2;
	}
	CUIRect Work;
	Screen.Margin(Screen.h / 100, &Work);
	CUIRect aBox[Count]{};
	if(!pUi->MouseButton(0))
		Drag = -1;

	// The same renderers supply the bounds for hit testing and drag offsets.
	for(int i = 0; i < Count; ++i)
	{
		const auto &D = Draft[i];
		if(!D.Enabled && i != Selected)
			continue;
		const int Layout[] = {D.X, D.Y, D.Scale, D.Opacity};
		if(i == 6)
			EroPerf::Draw(pGame, Work, true, 1, Layout, &aBox[i]);
		else if(i == 7)
			EroTeam::Draw(pGame, Work, true, Layout, &aBox[i]);
		else if(i == 13)
		{
			aBox[i] = EroChat::Place(EroChat::SafeArea(Screen), D.X, D.Y, P.m_Width, P.m_Height, P.m_Anchor);
			DrawChatSample(pGame, aBox[i], D);
		}
		else
			aBox[i] = Draw(pGame->TextRender(), Screen, i, Values[i][0] ? Values[i] : Items[i].Example, true);
	}
	const bool HasData = PanelWidget(Selected) || Selected == 13 || Values[Selected][0];
	for(auto &aValue : Values)
		aValue[0] = 0;

	if(!pUi->MouseHovered(&Panel) && pUi->MouseButtonClicked(0))
	{
		for(int i = Count - 1; i >= 0; --i)
		{
			const int Index = (Selected + i + 1) % Count;
			const auto &Box = aBox[Index];
			if(Box.w > 0 && pUi->MouseHovered(&Box))
			{
				const bool Resize = Index == 13 && Selected == 13;
				Selected = Index;
				s_Start = Box;
				s_Edges = 0;
				if(Resize)
				{
					const auto M = pUi->MousePos();
					s_Edges = (M.x < Box.x + 9 ? 1 : M.x > Box.x + Box.w - 9 ? 2 : 0) |
						(M.y < Box.y + 9 ? 4 : M.y > Box.y + Box.h - 9 ? 8 : 0);
				}
				Drag = Locked(Index) ? -1 : Index;
				s_Grab = pUi->MousePos() - vec2(Box.x, Box.y);
				break;
			}
		}
	}
	const auto &Box = aBox[Selected];
	auto &D = Draft[Selected];
	if(Drag == 13 && s_Edges)
	{
		const auto Safe = EroChat::SafeArea(Screen);
		const vec2 Delta = pUi->MousePos() - s_Grab - vec2(s_Start.x, s_Start.y);
		auto Resize = [&](float Start, float Size, float Origin, float Span, float Diff, int Edge, int Min, int Max, int &Length, int &Offset) {
			const bool Near = s_Edges & Edge;
			const bool Far = s_Edges & (2 * Edge);
			if(!Near && !Far)
				return;
			const float Limit = Near ? Start + Size - Origin : Origin + Span - Start;
			const int Upper = std::max(Min, std::min(Max, int(Limit + .01f)));
			Length = std::clamp(round_to_int(Size + (Near ? -Diff : Diff)), Min, Upper);
			float Position = Start - Origin + (Near ? Size - Length : 0);
			if(P.m_Anchor & (Edge == 1 ? 1 : 2))
				Position = Span - Length - Position;
			Offset = std::clamp(round_to_int(Position), 0, Edge == 1 ? 4096 : 600);
		};
		Resize(s_Start.x, s_Start.w, Safe.x, Safe.w, Delta.x, 1, 120, 1200, P.m_Width, D.X);
		Resize(s_Start.y, s_Start.h, Safe.y, Safe.h, Delta.y, 4, 90, 570, P.m_Height, D.Y);
	}
	else if(Drag >= 0)
	{
		const auto &Area = !PanelWidget(Selected) ? Screen : Work;
		D.X = Position(pUi->MouseX() - s_Grab.x - Area.x, Area.w - Box.w);
		D.Y = Position(pUi->MouseY() - s_Grab.y - Area.y, Area.h - Box.h);
		if(Selected == 13)
		{
			auto Offset = [&](float Mouse, float Span, int Bit, int Max) {
				float V = Mouse - 8;
				if(Snap)
					for(float Anchor : {0.f, Span / 2, Span})
						if(std::abs(V - Anchor) <= 7)
							V = Anchor;
				return std::clamp(round_to_int((P.m_Anchor & Bit) ? Span - V : V), 0, Max);
			};
			D.X = Offset(pUi->MouseX() - s_Grab.x, Screen.w - 16 - Box.w, 1, 4096);
			D.Y = Offset(pUi->MouseY() - s_Grab.y, Screen.h - 16 - Box.h, 2, 600);
		}
		if(Snap)
		{
			CUIRect Bounds = Area;
			if(Selected == 13)
				Screen.Margin(8, &Bounds);
			const float X = pUi->MouseX() - s_Grab.x - Bounds.x;
			const float Y = pUi->MouseY() - s_Grab.y - Bounds.y;
			for(float K : {0.f, .5f, 1.f})
			{
				const float Dx = X - (Bounds.w - Box.w) * K;
				const float Dy = Y - (Bounds.h - Box.h) * K;
				if(std::abs(Dx) < 22 || (K == 0 && Dx < 0) || (K == 1 && Dx > 0))
					CUIRect{Bounds.x + (Bounds.w - 1) * K, Bounds.y, 1, Bounds.h}.Draw(Accent.WithAlpha(std::abs(Dx) <= 7 ? .95f : .4f), 0, 0);
				if(std::abs(Dy) < 22 || (K == 0 && Dy < 0) || (K == 1 && Dy > 0))
					CUIRect{Bounds.x, Bounds.y + (Bounds.h - 1) * K, Bounds.w, 1}.Draw(Accent.WithAlpha(std::abs(Dy) <= 7 ? .95f : .4f), 0, 0);
			}
		}
	}
	if(Box.w > 0)
		Box.DrawOutline(Accent);
	if(Selected == 13 && !Locked(13))
		for(float K : {0.f, .5f, 1.f})
			for(float Side : {0.f, 1.f})
			{
				CUIRect{Box.x + K * (Box.w - 7), Box.y + Side * (Box.h - 7), 7, 7}.Draw(Accent, IGraphics::CORNER_ALL, 2);
				CUIRect{Box.x + Side * (Box.w - 7), Box.y + K * (Box.h - 7), 7, 7}.Draw(Accent, IGraphics::CORNER_ALL, 2);
			}
	if(Drag < 0)
	{
		Panel.Draw(Theme.m_Back.WithAlpha(.97f), IGraphics::CORNER_ALL, 9);
		CUIRect Body;
		Panel.Margin(12, &Body);
		auto Line = [&](float Height) {
			CUIRect Row;
			Body.HSplitTop(Height, &Row, &Body);
			Body.HSplitTop(5, nullptr, &Body);
			return Row;
		};
		auto Label = [&](CUIRect R, const char *pName) {
			pGame->TextRender()->TextColor(Theme.m_Text);
			pUi->DoLabel(&R, pName, 11, TEXTALIGN_MC);
		};
		auto Button = [&](int Id, CUIRect R, const char *pName, bool Active = false) {
			const bool Hover = pUi->MouseHovered(&R);
			const float Mix = EroBrowserStyle::Motion(&s_aButtons[Id], Hover || Active ? 1.f : 0.f, true, .12f);
			R.Draw(EroThemes::Blend(Theme.m_Panel, Accent, .28f * Mix), IGraphics::CORNER_ALL, 5);
			if(Active)
				R.DrawOutline(Accent);
			Label(R, pName);
			return pUi->DoButtonLogic(&s_aButtons[Id], 0, &R, BUTTONFLAG_LEFT);
		};
		CUIRect A, B, C;
		Line(23).VSplitRight(124, &A, &B);
		Label(A, !D.Enabled || (!PanelWidget(Selected) && !HasData) ? Localize("Preview") : "Ero HUD Studio");
		if(Button(8, B, Localize("Move panel")))
			s_Right = !s_Right;
		int NextSelection = Selected;
		if(Selected == 13)
		{
			Line(21).VSplitMid(&A, &B, 5);
			if(Button(27, A, Localize("All widgets")))
				NextSelection = 0;
			char aSize[64];
			str_format(aSize, sizeof(aSize), "Ero Chat  %d × %d", round_to_int(Box.w), round_to_int(Box.h));
			Label(B, aSize);
		}
		else
		{
			for(int i = 0; i < Count; i += 2)
			{
				Line(21).VSplitMid(&A, &B, 5);
				for(int j = i; j < i + 2; ++j)
					if(Button(j < 8 ? j : j + 10, j == i ? A : B, Localize(Items[j].Name), Selected == j))
						NextSelection = j;
			}
		}
		Line(21).VSplitLeft(86, &A, &B);
		B.VSplitMid(&B, &C, 4);
		if(Button(26, C, Localize(Locked(Selected) ? "Unlock" : "Lock"), Locked(Selected)))
			Locks ^= 1 << Selected;
		if(pUi->MouseHovered(&C) && g_Config.m_EroSmartHints)
			pGame->m_Tooltips.DoToolTip(&s_aButtons[26], &C, Localize("Lock this position against dragging."));
		if(Button(9, A, Localize("Visible"), D.Enabled))
			D.Enabled ^= 1;
		if(Button(10, B, Localize("Snap"), Snap))
			Snap = !Snap;
		auto Slider = [&](int Id, const char *pName, int &Value, int Min, int Max) {
			Line(19).VSplitLeft(126, &A, &B);
			char aText[96];
			str_format(aText, sizeof(aText), Selected == 13 && Id != 12 && Id != 28 && Id != 29 ? "%s  %d" : "%s  %d%%", pName, Value);
			Label(A, aText);
			Value = Min + round_to_int((Max - Min) * pUi->DoScrollbarH(&s_aButtons[Id], &B, float(Value - Min) / (Max - Min), &Accent));
		};
		if(Selected == 13)
		{
			const char *apStyles[] = {Localize("Minimalism"), "Bubble", Localize("Classic")};
			auto Row = Line(22);
			const float Width = Row.w / 3;
			for(int i = 0; i < 3; ++i)
			{
				Row.VSplitLeft(Width, &A, &Row);
				A.VMargin(1, &A);
				if(Button(40 + i, A, apStyles[i], D.Style == i))
				{
					D.Style = i;
					P.m_Panel = i == 2 ? 35 : 55;
					P.m_Radius = i == 2 ? 0 : 6;
					P.m_Gap = i == 1 ? 3 : 0;
				}
			}
			Slider(11, Localize("Font size"), D.Scale, 8, 24);
			Slider(12, Localize("Text opacity"), D.Opacity, 0, 100);
			Slider(28, Localize("Background"), P.m_Panel, 0, 100);
			Slider(29, Localize("Input field"), P.m_Input, 0, 100);
			const bool Expanded = EroChat::Advanced;
			if(Button(30, Line(20), Localize("Advanced"), Expanded))
				EroChat::Advanced = !Expanded;
			if(Expanded)
			{
				Slider(31, Localize("Rounding"), P.m_Radius, 0, 24);
				Slider(32, Localize("Message gap"), P.m_Gap, 0, 20);
				Slider(33, Localize("Outline width"), P.m_Outline, 0, 3);
				Slider(34, Localize("Messages"), P.m_Limit, 1, 64);
				Slider(35, Localize("Display (s)"), P.m_Hold, 1, 60);
				Slider(36, Localize("Fade (0.1 s)"), P.m_Fade, 1, 100);
				const char *apAnchors[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
				Line(19).VSplitMid(&A, &B, 4);
				Label(A, Localize("Anchor"));
				if(Button(48, B, Localize(apAnchors[P.m_Anchor])))
				{
					P.m_Anchor = (P.m_Anchor + 1) % 4;
					const auto Safe = EroChat::SafeArea(Screen);
					D.X = std::max(0, round_to_int((P.m_Anchor & 1) ? Safe.x + Safe.w - Box.x - Box.w : Box.x - Safe.x));
					D.Y = std::max(0, round_to_int((P.m_Anchor & 2) ? Safe.y + Safe.h - Box.y - Box.h : Box.y - Safe.y));
				}
				auto Color = [&](int Id, CUIRect R, const char *pName, int &Index) {
					CUIRect Dot;
					R.VSplitRight(18, &R, &Dot);
					Dot.Margin(3, &Dot);
					Dot.Draw(Tint(Index, Id == 43 ? Theme.m_Panel : Theme.m_Text), IGraphics::CORNER_ALL, 4);
					if(Button(Id, R, pName, Index != 0))
						Index = (Index + 1) % 6;
				};
				Line(20).VSplitMid(&A, &B, 4);
				Color(43, A, Localize("Background"), D.Color);
				Color(44, B, Localize("Nicknames"), P.m_Nick);
				Line(20).VSplitMid(&A, &B, 4);
				Color(45, A, Localize("Messages"), P.m_Body);
				Color(46, B, Localize("Mentions"), P.m_Mention);
				Line(20).VSplitMid(&A, &B, 4);
				Color(47, A, Localize("Outline"), P.m_Stroke);
				Label(B, Localize("Click to cycle"));
			}
		}
		else
		{
			Slider(11, Localize("Scale"), D.Scale, !PanelWidget(Selected) ? 50 : 70, !PanelWidget(Selected) ? 200 : 160);
			Slider(12, Localize("Opacity"), D.Opacity, !PanelWidget(Selected) ? 10 : 15, 100);
			const char *apColors[] = {"Theme", "Accent", "White", "Mint", "Gold", "Blue"};
			const char *apStyles[] = {"Minimal", "Rounded", "Accent line"};
			Line(23).VSplitMid(&A, &B, 5);
			if(Button(13, A, Localize(apColors[D.Color])))
				D.Color = (D.Color + 1) % 6;
			if(Button(14, B, Localize(apStyles[D.Style])))
				D.Style = (D.Style + 1) % 3;
		}
		Line(25).VSplitLeft(86, &A, &B);
		B.VSplitLeft(5, nullptr, &B);
		B.VSplitMid(&B, &C, 5);
		if(Button(15, A, Localize("Reset")))
		{
			Locks &= ~(1 << Selected);
			if(Selected == 13)
				P = {};
			D = {Selected == 13 ? D.Enabled : 0, Items[Selected].DefaultX, Items[Selected].DefaultY, Selected == 13 ? 12 : 100, Selected == 6 ? 90 : Selected == 7 ? 87 : 100, 0, 1};
		}
		if(Button(16, B, Localize("Cancel")))
		{
			ClearDraft();
			Finish(false);
		}
		else if(Button(17, C, Localize("Save"), true))
		{
			ClearDraft();
			Finish(true);
		}
		if(Selected != 13 && NextSelection == 13)
		{
			const auto &Chat = Draft[13];
			const auto ChatBox = EroChat::Place(EroChat::SafeArea(Screen), Chat.X, Chat.Y, P.m_Width, P.m_Height, P.m_Anchor);
			s_Right = ChatBox.Center().x < Screen.Center().x;
		}
		Selected = NextSelection;
	}
	if(Editing && pUi->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
	{
		if(Selected == 13 && EroChat::Advanced)
			EroChat::Advanced = false;
		else
			Suspend();
	}
	pGame->TextRender()->TextColor(Old);
}

void CMenus::OnRender()
{
	const bool Focus = GameClient()->WindowFocused();
	if(m_DisplayTrial.m_Deadline)
	{
		const bool OwnDialog = m_Popup == POPUP_CONFIRM && m_aPopupButtons[BUTTON_CONFIRM].m_pfnCallback == &CMenus::AcceptDisplay;
		const auto Left = m_DisplayTrial.m_Deadline - time_get();
		if(!OwnDialog || !Focus || !IsActive() || Left <= 0)
		{
			if(OwnDialog)
				m_Popup = POPUP_NONE;
			RevertDisplay();
			Ui()->ClearHotkeys();
		}
		else
			str_format(m_aPopupMessage, sizeof(m_aPopupMessage), Localize("Reverting in %d seconds"), int((Left + time_freq() - 1) / time_freq()));
	}
	if(!Focus && IsActive())
	{
		Ui()->SetHotItem(nullptr);
		Ui()->SetActiveItem(nullptr);
		Ui()->ClearHotkeys();
		EroWidgets::Drag = -1;
	}
	if(EroWait::Approved && EroWait::s_Next && Client()->State() == IClient::STATE_OFFLINE)
	{
		if(m_Popup != POPUP_DISCONNECTED || !EroWait::Full(Client()) || str_comp(EroWait::s_aAddress, Client()->ConnectAddressString()))
			EroWait::s_Next = 0;
		else if(Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
			EroWait::s_Next = 0;
		else if(time_get() >= EroWait::s_Next)
		{
			EroWait::s_Retrying = true;
			EroWait::s_Next = time_get() + 10 * time_freq();
			Client()->Connect(EroWait::s_aAddress);
		}
	}
	EroMarketTick(GameClient());
	if(Client()->State() != IClient::STATE_ONLINE && Client()->State() != IClient::STATE_DEMOPLAYBACK)
		SetActive(true);

	if(Client()->State() == IClient::STATE_ONLINE && GameClient()->m_ServerMode == CGameClient::SERVERMODE_PUREMOD)
	{
		Client()->Disconnect();
		SetActive(true);
		PopupMessage(Localize("Disconnected"), Localize("The server is running a non-standard tuning on a pure game type."), Localize("Ok"));
	}

	if(!IsActive())
	{
		if(Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		{
			SetActive(true);
		}
		else if(Client()->State() != IClient::STATE_DEMOPLAYBACK)
		{
			Ui()->ClearHotkeys();
			return;
		}
	}

	Ui()->StartCheck();
	UpdateColors();

	if(!Focus)
	{
		Ui()->FinishCheck();
		return;
	}
	Ui()->Update();

	if(m_CameraEditor && (m_Popup != POPUP_NONE || Client()->State() != IClient::STATE_ONLINE || GameClient()->m_Snap.m_SpecInfo.m_Active || !GameClient()->m_Camera.ZoomAllowed()))
		m_CameraEditor = false;
	if(m_CameraEditor)
	{
		Ui()->MapScreen();
		const auto Theme = EroThemes::Current();
		const CUIRect Screen = *Ui()->Screen();
		CUIRect Panel{Screen.w - 289, 16, 273, 176};
		Panel.Draw(Theme.m_Back.WithAlpha(.95f), IGraphics::CORNER_ALL, 8);
		Panel.DrawOutline(Theme.m_Accent.WithAlpha(.45f));
		Panel.Margin(11, &Panel);
		auto Row = [&]() {
			CUIRect R;
			Panel.HSplitTop(22, &R, &Panel);
			Panel.HSplitTop(4, nullptr, &Panel);
			return R;
		};
		CUIRect R = Row();
		Ui()->DoLabel(&R, Localize("Camera"), 14, TEXTALIGN_ML);
		auto Slider = [&](int &Value, const char *pLabel) {
			CUIRect Rect = Row();
			Ui()->DoScrollbarOption(&Value, &Value, &Rect, pLabel, 0, 100);
		};
		Slider(g_Config.m_EroVelocity, Localize("Velocity Camera"));
		Slider(g_Config.m_EroStabilizer, Localize("Camera Stabilizer"));
		static CButtonContainer s_Freeze, s_Center, s_Done;
		R = Row();
		if(DoButton_Menu(&s_Freeze, Localize("Freeze Camera"), g_Config.m_EroFreeze, &R))
			g_Config.m_EroFreeze ^= 1;
		R = Row();
		if(DoButton_Menu(&s_Center, Localize("Smart Recenter"), g_Config.m_EroRecenter, &R))
			g_Config.m_EroRecenter ^= 1;
		R = Row();
		if(DoButton_Menu(&s_Done, Localize("Done"), 0, &R) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		{
			m_CameraEditor = false;
			Ui()->SetActiveItem(nullptr);
		}
		RenderTools()->RenderCursor(Ui()->MousePos(), 24.f);
		Ui()->FinishCheck();
		Ui()->ClearHotkeys();
		return;
	}

	if(EroWidgets::Editing && m_Popup != POPUP_NONE)
		EroWidgets::Suspend();
	if(EroWidgets::Editing)
	{
		if(Focus)
			RenderHudEditor(GameClient());
		RenderTools()->RenderCursor(Ui()->MousePos(), 24.f);
		Ui()->FinishCheck();
		Ui()->ClearHotkeys();
		return;
	}

	if(IsActive())
		Ui()->DoBackButton();

	EroThemes::PreviewVisible = false;
	Render();
	if(!EroThemes::PreviewVisible)
		EroThemes::Preview = {};

	if(IsActive())
	{
		Ui()->RenderBackButton();
		RenderPetalTrail(Graphics(), Ui()->MousePos(), Client()->State() == IClient::STATE_OFFLINE);
		RenderTools()->RenderCursor(Ui()->MousePos(), 24.0f);
	}

	// render debug information
	if(g_Config.m_Debug)
		Ui()->DebugRender(2.0f, Ui()->Screen()->h - 12.0f);

	if(Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		SetActive(false);

	Ui()->FinishCheck();
	Ui()->ClearHotkeys();
}

void CMenus::UpdateColors()
{
	ms_GuiColor = color_cast<ColorRGBA>(ColorHSLA(g_Config.m_UiColor, true));

	ms_ColorTabbarInactiveOutgame = EroThemes::Secondary();
	ms_ColorTabbarActiveOutgame = EroThemes::Current().m_Panel;
	ms_ColorTabbarHoverOutgame = EroThemes::Current().m_Accent.WithAlpha(.25f);

	ms_ColorTabbarInactiveIngame = ms_ColorTabbarInactiveOutgame.WithAlpha(ms_GuiColor.a * .8f);
	ms_ColorTabbarActiveIngame = ms_ColorTabbarActiveOutgame.WithAlpha(ms_GuiColor.a);
	ms_ColorTabbarHoverIngame = ms_ColorTabbarHoverOutgame.WithAlpha(.75f);
}

void CMenus::RenderBackground()
{
	const float ScreenHeight = 300.0f;
	const float ScreenWidth = ScreenHeight * Graphics()->ScreenAspect();
	Graphics()->MapScreenToSize(ScreenWidth, ScreenHeight);

	// render background color
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(ms_GuiColor.WithAlpha(1.0f));
	const IGraphics::CQuadItem BackgroundQuadItem = IGraphics::CQuadItem(0, 0, ScreenWidth, ScreenHeight);
	Graphics()->QuadsDrawTL(&BackgroundQuadItem, 1);
	Graphics()->QuadsEnd();

	// render the tiles
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.045f);
	const float Size = 15.0f;
	const float OffsetTime = std::fmod(Client()->GlobalTime() * 0.15f, 2.0f);
	IGraphics::CQuadItem aCheckerItems[64];
	size_t NumCheckerItems = 0;
	const int NumItemsWidth = std::ceil(ScreenWidth / Size);
	const int NumItemsHeight = std::ceil(ScreenHeight / Size);
	for(int y = -2; y < NumItemsHeight; y++)
	{
		for(int x = 0; x < NumItemsWidth + 4; x += 2)
		{
			aCheckerItems[NumCheckerItems] = IGraphics::CQuadItem((x - 2 * OffsetTime + (y & 1)) * Size, (y + OffsetTime) * Size, Size, Size);
			NumCheckerItems++;
			if(NumCheckerItems == std::size(aCheckerItems))
			{
				Graphics()->QuadsDrawTL(aCheckerItems, NumCheckerItems);
				NumCheckerItems = 0;
			}
		}
	}
	if(NumCheckerItems != 0)
		Graphics()->QuadsDrawTL(aCheckerItems, NumCheckerItems);
	Graphics()->QuadsEnd();

	// render border fade
	Graphics()->TextureSet(m_TextureBlob);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	const IGraphics::CQuadItem BlobQuadItem = IGraphics::CQuadItem(-100, -100, ScreenWidth + 200, ScreenHeight + 200);
	Graphics()->QuadsDrawTL(&BlobQuadItem, 1);
	Graphics()->QuadsEnd();

	// restore screen
	Ui()->MapScreen();
}

int CMenus::DoButton_CheckBox_Tristate(const void *pId, const char *pText, TRISTATE Checked, const CUIRect *pRect)
{
	switch(Checked)
	{
	case TRISTATE::NONE:
		return DoButton_CheckBox_Common(pId, pText, "", pRect, BUTTONFLAG_LEFT);
	case TRISTATE::SOME:
		return DoButton_CheckBox_Common(pId, pText, "O", pRect, BUTTONFLAG_LEFT);
	case TRISTATE::ALL:
		return DoButton_CheckBox_Common(pId, pText, "X", pRect, BUTTONFLAG_LEFT);
	default:
		dbg_assert_failed("Invalid tristate. Checked: %d", static_cast<int>(Checked));
	}
}

int CMenus::MenuImageScan(const char *pName, int IsDir, int DirType, void *pUser)
{
	const char *pExtension = ".png";
	CMenuImage MenuImage;
	CMenus *pSelf = static_cast<CMenus *>(pUser);
	if(IsDir || !str_endswith(pName, pExtension) || str_length(pName) - str_length(pExtension) >= (int)sizeof(MenuImage.m_aName))
		return 0;

	char aPath[IO_MAX_PATH_LENGTH];
	str_format(aPath, sizeof(aPath), "menuimages/%s", pName);

	CImageInfo Info;
	if(!pSelf->Graphics()->LoadPng(Info, aPath, DirType))
	{
		log_error("menus", "Failed to load menu image from '%s'", aPath);
		return 0;
	}
	if(Info.m_Format != CImageInfo::FORMAT_RGBA)
	{
		Info.Free();
		log_error("menus", "Failed to load menu image from '%s': must be an RGBA image", aPath);
		return 0;
	}

	MenuImage.m_OrgTexture = pSelf->Graphics()->LoadTextureRaw(Info, 0, aPath);

	ConvertToGrayscale(Info);
	MenuImage.m_GreyTexture = pSelf->Graphics()->LoadTextureRawMove(Info, 0, aPath);

	str_truncate(MenuImage.m_aName, sizeof(MenuImage.m_aName), pName, str_length(pName) - str_length(pExtension));
	pSelf->m_vMenuImages.push_back(MenuImage);

	pSelf->RenderLoading(Localize("Preparing game resources"), Localize("Loading menu images"), 0);

	return 0;
}

const CMenus::CMenuImage *CMenus::FindMenuImage(const char *pName)
{
	for(auto &Image : m_vMenuImages)
		if(str_comp(Image.m_aName, pName) == 0)
			return &Image;
	return nullptr;
}

void CMenus::SetMenuPage(int NewPage)
{
	const int OldPage = m_MenuPage;
	m_MenuPage = NewPage;
	if(NewPage >= PAGE_INTERNET && NewPage <= PAGE_FAVORITE_COMMUNITY_5)
	{
		g_Config.m_UiPage = NewPage;
		bool ForceRefresh = false;
		if(m_ForceRefreshLanPage && NewPage == PAGE_LAN)
		{
			ForceRefresh = true;
			m_ForceRefreshLanPage = false;
		}
		if(OldPage != NewPage || ForceRefresh)
		{
			RefreshBrowserTab(ForceRefresh);
		}
	}
}

void CMenus::RefreshBrowserTab(bool Force)
{
	if(g_Config.m_UiPage == PAGE_INTERNET)
	{
		if(Force || ServerBrowser()->GetCurrentType() != IServerBrowser::TYPE_INTERNET)
		{
			if(Force || ServerBrowser()->GetCurrentType() == IServerBrowser::TYPE_LAN)
			{
				Client()->RequestDDNetInfo();
			}
			ServerBrowser()->Refresh(IServerBrowser::TYPE_INTERNET);
			UpdateCommunityCache(true);
		}
	}
	else if(g_Config.m_UiPage == PAGE_LAN)
	{
		if(Force || ServerBrowser()->GetCurrentType() != IServerBrowser::TYPE_LAN)
		{
			ServerBrowser()->Refresh(IServerBrowser::TYPE_LAN);
			UpdateCommunityCache(true);
		}
	}
	else if(g_Config.m_UiPage == PAGE_FAVORITES)
	{
		if(Force || ServerBrowser()->GetCurrentType() != IServerBrowser::TYPE_FAVORITES)
		{
			if(Force || ServerBrowser()->GetCurrentType() == IServerBrowser::TYPE_LAN)
			{
				Client()->RequestDDNetInfo();
			}
			ServerBrowser()->Refresh(IServerBrowser::TYPE_FAVORITES);
			UpdateCommunityCache(true);
		}
	}
	else if(g_Config.m_UiPage >= PAGE_FAVORITE_COMMUNITY_1 && g_Config.m_UiPage <= PAGE_FAVORITE_COMMUNITY_5)
	{
		const int BrowserType = g_Config.m_UiPage - PAGE_FAVORITE_COMMUNITY_1 + IServerBrowser::TYPE_FAVORITE_COMMUNITY_1;
		if(Force || ServerBrowser()->GetCurrentType() != BrowserType)
		{
			if(Force || ServerBrowser()->GetCurrentType() == IServerBrowser::TYPE_LAN)
			{
				Client()->RequestDDNetInfo();
			}
			ServerBrowser()->Refresh(BrowserType);
			UpdateCommunityCache(true);
		}
	}
}

void CMenus::ForceRefreshLanPage()
{
	m_ForceRefreshLanPage = true;
}

void CMenus::SetShowStart(bool ShowStart)
{
	m_ShowStart = ShowStart;
}

void CMenus::ShowQuitPopup()
{
	m_Popup = POPUP_QUIT;
}

void CMenus::JoinTutorial()
{
	m_JoinTutorial.m_Queued = true;
	m_JoinTutorial.m_Status = CJoinTutorial::EStatus::REFRESHING;
	m_JoinTutorial.m_TryRefresh = false;
	m_JoinTutorial.m_TriedRefresh = false;
	m_JoinTutorial.m_LocalServerState = CJoinTutorial::ELocalServerState::NOT_TRIED;
	m_JoinTutorial.m_StateChange = time_get_nanoseconds();
}
