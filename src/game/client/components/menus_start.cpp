/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus_start.h"

#include "ero_market.h"
#include "ero_backgrounds.h"
#include "ero_sakura.h"
#include "ero_themes.h"
#include "ero_browser_style.h"

#include <base/time.h>
#include <future>
#include <ctime>
#include <base/log.h>

#include <engine/client/updater.h>
#include <engine/font_icons.h>
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/textrender.h>

#include <generated/client_data.h>

#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/localization.h>
#include <game/version.h>

#if defined(CONF_PLATFORM_ANDROID)
#include <android/android_main.h>
#endif

static IGraphics::CTextureHandle s_Flow;

void EroBg::DrawLogo(IGraphics *pGraphics, float CenterX, float Y, float Size)
{
	if(!s_Flow.IsValid() || s_Flow.IsNullTexture())
		return;
	pGraphics->TextureSet(s_Flow);
	pGraphics->QuadsBegin();
	IGraphics::CQuadItem Quad(CenterX - Size / 2, Y, Size, Size);
	pGraphics->QuadsDrawTL(&Quad, 1);
	pGraphics->QuadsEnd();
	pGraphics->TextureClear();
}

#if defined(CONF_FAMILY_WINDOWS)
namespace EroUpdates
{
	enum EState { HIDDEN, LOCKED, OFFER, FETCHING, VERIFYING, READY, FAILED, CHECKING, RETRYING, CURRENT_VERSION, MISSING_HELPER, BAD_SIGNATURE, NO_NETWORK, RATE_LIMIT, BAD_METADATA, ACCESS_DENIED, START_FAILED, DOWNLOAD_FAILED };
	static EState s_State;
	static char s_aVersion[32];
	static int s_Percent;
	void Launch(bool Manual);
	void Poll();
	static long long s_Reset;
	static unsigned s_Length;
	static std::future<EState> s_Start;

	bool CanCheck()
	{
		return !s_Start.valid() && s_State != CHECKING && s_State != RETRYING && s_State != FETCHING &&
			s_State != VERIFYING && s_State != READY && (s_State != RATE_LIMIT || std::time(nullptr) >= s_Reset);
	}

	const char *Status()
	{
		switch(s_State)
		{
		case CHECKING: return Localize("Checking for updates…");
		case RETRYING: return Localize("Network error. Retrying…");
		case CURRENT_VERSION: return Localize("No updates available");
		case MISSING_HELPER: return Localize("EroUpdater.exe missing");
		case START_FAILED: return Localize("Cannot start updater");
		case NO_NETWORK: return Localize("Update network error");
		case ACCESS_DENIED: return Localize("GitHub access denied");
		case BAD_SIGNATURE: return Localize("Update signature invalid or missing");
		case DOWNLOAD_FAILED: return Localize("Update download failed");
		case BAD_METADATA: return Localize("Invalid release data");
		case RATE_LIMIT:
		{
			static char aWait[128];
			const auto Seconds = s_Reset - std::time(nullptr);
			if(Seconds <= 0)
				return Localize("Ready to check again");
			str_format(aWait, sizeof(aWait), Localize("Update check · retry in %lld s"), Seconds);
			return aWait;
		}
		case OFFER: return Localize("Update available in main menu");
		case LOCKED: return Localize("Signing key required");
		case FETCHING: return Localize("Downloading update");
		case VERIFYING: return Localize("Verifying update");
		case READY: return Localize("Restarting client");
		default: return Localize("Update failed");
		}
	}
	bool Send(char Code);
}
#endif

void CMenusStart::RenderStartMenu(CUIRect MainView, double Age)
{
	GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_START);

	const auto Theme = EroThemes::Current();
	const auto Tile = EroThemes::Blend(Theme.m_Panel, Theme.m_Accent, .13f);
	const auto Ink = EroThemes::Readable(Theme.m_Text, Theme.m_Back);
	const auto OldColor = TextRender()->GetTextColor();
	const CUIRect Screen = *Ui()->Screen();
	const int Scene = g_Config.m_EroHomeScene;
	EroBg::Draw(GameClient(), Screen, Scene);
	if(EroBg::Fullscreen)
	{
		static CButtonContainer ReturnId;
		CUIRect Back{Screen.x + 12, Screen.y + Screen.h - 42, 154, 30};
		if(GameClient()->m_Menus.DoButton_Menu(&ReturnId, Localize("Back to gallery  [Esc]"), 0, &Back) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
			EroBg::Fullscreen = false;
		return;
	}

	const auto Outline = TextRender()->GetTextOutlineColor();
	TextRender()->TextOutlineColor(0, 0, 0, .12f);
	const float S = Screen.h / 600.f;
	const float W = std::min(Screen.w - 32 * S, g_Config.m_EroHomeWidth * .94f * S);
	const float X = Screen.Center().x + (Screen.w - W - 32 * S) * (g_Config.m_EroHomePosition - 50) * .01f;
	auto Row = [&](float Y, float Width, float Height) {
		return CUIRect{X - Width / 2, Screen.y + Y * S, Width, Height * S};
	};
	if(m_Cached != g_Config.m_EroHomeButtons)
	{
		m_Cached = g_Config.m_EroHomeButtons;
		m_Saved = EroHome::Parse(m_Cached.c_str());
	}
	auto Tool = [&](int I) {
		return CUIRect{Screen.x + Screen.w - (48 + 38 * I) * S, Screen.y + 10 * S, 34 * S, 36 * S};
	};
	auto Links = Row(532, 252 * S, 28);
	Links.w = 76 * S;
	auto News = Links, Website = Links;
	News.x += 88 * S;
	Website.x += 176 * S;
	const std::array<CUIRect, 11> Defaults = {Tool(2), Row(359, W * .83f, 46), Tool(1), Tool(0), Row(249, W * .83f, 46), Row(304, W * .83f, 46), Links, News, Website, Row(564, std::min(410 * S, Screen.w - 16 * S), 30), Row(423, W, 79)};
	auto Boxes = Defaults;
	CUIRect ToolsBox{m_Right ? Screen.x + Screen.w - 172 : Screen.x + 8, Screen.y + 54, 164, 162};
	const auto Mouse = Ui()->MousePos();
	if(m_Editing && m_Drag >= 0)
	{
		if(!Ui()->MouseButton(0))
			m_Drag = -1;
		else
		{
			auto &Draft = m_Draft[m_Drag];
			const auto B = EroHome::Place(Defaults[m_Drag], Screen, Draft);
			Draft.m_X = EroHome::Position(Mouse.x - m_Grab.x - Screen.x - 4, Screen.w - B.w - 8, m_Snap);
			Draft.m_Y = EroHome::Position(Mouse.y - m_Grab.y - Screen.y - 4, Screen.h - B.h - 8, m_Snap);
		}
	}
	const auto &Layout = m_Editing ? m_Draft : m_Saved;
	for(int i = 0; i < 11; i++)
		Boxes[i] = EroHome::Place(Defaults[i], Screen, Layout[i]);
	const bool Valid = EroHome::Clear(Boxes);
	if(!Valid && !m_Editing)
		Boxes = Defaults;
	int NewPage = -1;
	static CButtonContainer s_Buttons[10];
	auto Action = [&](int Id, CUIRect R, const char *pLabel, const char *pIcon = nullptr) {
		if(Id != 9)
			R = Boxes[Id];
		const float Unit = S * ((Valid || m_Editing) ? Layout[Id].m_Scale * .01f : 1.f);
		const float Phase = EroMotion::Enter(Age, .22f, Id == 4 ? 1 : Id == 5 ? 2 :
								      Id == 9         ? 3 :
											0);
		const float Opacity = .55f + .45f * Phase;
		R.y += (1 - Phase) * 5 * Unit;
		const CUIRect Hit = R;
		const bool Hover = Ui()->MouseHovered(&R);
		const bool Main = Id == 1 || Id == 4 || Id == 5 || Id == 9;
		const float Light = EroBrowserStyle::Feedback(Ui(), &s_Buttons[Id], R);
		const auto Fill = EroThemes::Blend((Id == 4 || Id == 9) ? Theme.m_Accent : Tile, Theme.m_Text, Light * .24f);
		if(Main || Light > 0)
			R.Draw(Fill.WithAlpha(Opacity * (Main ? Fill.a : std::min(1.f, Light * 2))), IGraphics::CORNER_ALL, std::min(R.h * .22f, g_Config.m_EroPanelRadius * .8f * Unit));
		const auto Foreground = Main || Hover ? EroThemes::Readable(Theme.m_Text, Fill) : Id == 7 && g_Config.m_UiUnreadNews ? Theme.m_Accent : Ink;
		TextRender()->TextColor(Foreground.WithAlpha(Foreground.a * Opacity));
		if(pIcon)
		{
			CUIRect Glyph = R;
			if(Main)
			{
				const float LabelWidth = std::min(R.w - 40 * Unit, TextRender()->TextWidth(20 * Unit, pLabel));
				R.VMargin((R.w - LabelWidth - 36 * Unit) / 2, &R);
				R.VSplitLeft(26 * Unit, &Glyph, &R);
				R.VSplitLeft(10 * Unit, nullptr, &R);
			}
			else if(Hover)
				GameClient()->m_Tooltips.DoToolTip(&s_Buttons[Id], &R, pLabel);
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			if(Main)
				Ui()->DoLabel(&Glyph, pIcon, 20 * Unit, TEXTALIGN_MC);
			else
				EroBrowserStyle::DrawNavigationIcon(Ui(), TextRender(), Glyph, pIcon, EroThemes::Blend(ColorRGBA(1, 1, 1), Theme.m_Accent, Light).WithAlpha(Opacity));
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
		if(Main || !pIcon)
			Ui()->DoLabel(&R, pLabel, (Main ? 20 : 14) * Unit, TEXTALIGN_MC);
		TextRender()->TextColor(Ink);
		return !m_Editing && Ui()->DoButtonLogic(&s_Buttons[Id], 0, &Hit, BUTTONFLAG_LEFT);
	};

	TextRender()->TextColor(Ink);
	if(g_Config.m_EroMenuLogo)
		EroBg::DrawLogo(Graphics(), Screen.x + 44 * S, Screen.y + 9 * S, 38 * S);
	CUIRect Brand{Screen.x + 77 * S, Screen.y + 10 * S, 90 * S, 36 * S};
	Ui()->DoLabel(&Brand, "EroClient", 18 * S, TEXTALIGN_ML);
	Brand.x += 98 * S;
	Brand.w = 96 * S;
	Ui()->DoLabel(&Brand, CLIENT_RELEASE_VERSION, 12 * S, TEXTALIGN_ML);
#if defined(CONF_FAMILY_WINDOWS)
	{
		using namespace EroUpdates;
		Poll();
		if(!m_Editing && (s_State == OFFER || s_State == FETCHING || s_State == VERIFYING || s_State == READY))
		{
			CUIRect Panel = Boxes[9];
			Panel.Draw(Tile, IGraphics::CORNER_ALL, 4 * S);
			Panel.VMargin(6 * S, &Panel);
			CUIRect Right;
			Panel.VSplitRight(170 * S, &Panel, &Right);
			char aLabel[128];
			str_format(aLabel, sizeof(aLabel), "%s  %s", Localize("Update available"), s_aVersion);
			const bool StatusOnly = s_State >= FAILED;
			if(StatusOnly)
				str_copy(aLabel, Status());
			else if(s_State == FETCHING)
				str_format(aLabel, sizeof(aLabel), "%s   %d%%", s_aVersion, s_Percent);
			Ui()->DoLabel(&Panel, aLabel, 12 * S, TEXTALIGN_MC);
			if(s_State == OFFER || StatusOnly)
			{
				if(CanCheck() && Action(9, Right, s_State == OFFER ? Localize("Update client") : Localize("Retry")))
				{
					if(StatusOnly)
						Launch(true);
					else if(Send('D'))
					{
						s_Percent = 0;
						s_State = FETCHING;
					}
				}
			}
			else if(s_State == FETCHING)
			{
				Right.HMargin(11 * S, &Right);
				Ui()->RenderProgressBar(Right, s_Percent / 100.f);
			}
			else
			{
				const bool Safe = Client()->State() == IClient::STATE_OFFLINE && !GameClient()->Editor()->HasUnsavedData() && !Ui()->IsPopupOpen();
				const char *pStatus = s_State == LOCKED ? Localize("Signing key required") :
					s_State == VERIFYING ? Localize("Verifying update") : !Safe ? Localize("Save and close editor") : Localize("Restarting client");
				Ui()->DoLabel(&Right, pStatus, 12 * S, TEXTALIGN_MC);
				if(s_State == READY && Safe && Send('I'))
				{
					s_State = HIDDEN;
					Client()->Quit();
				}
			}
		}
	}
#endif
	if(Action(0, Tool(2), Localize("Console"), FontIcon::TERMINAL))
		GameClient()->m_GameConsole.Toggle(CGameConsole::CONSOLETYPE_LOCAL);
	if(Action(2, Tool(1), Localize("Minimize"), FontIcon::MINUS))
		Console()->ExecuteLine("minimize", IConsole::CLIENT_ID_UNSPECIFIED);
	const bool Close = Action(3, Tool(0), Localize("Quit"), FontIcon::XMARK);

	if(g_Config.m_EroMenuLogo)
		EroBg::DrawLogo(Graphics(), X, Screen.y + 60 * S, 132 * S);
	CUIRect Title = Row(188, W, 46);
	Ui()->DoLabel(&Title, "EroClient", 40 * S, TEXTALIGN_MC);
	if(Action(4, Row(249, W * .83f, 46), Localize("Play", "Start menu"), FontIcon::PLAY) || (!m_Editing && Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER)) || CheckHotKey(KEY_P))
		NewPage = g_Config.m_UiPage >= CMenus::PAGE_INTERNET && g_Config.m_UiPage <= CMenus::PAGE_FAVORITE_COMMUNITY_5 ? g_Config.m_UiPage : CMenus::PAGE_INTERNET;
	if(Action(5, Row(304, W * .83f, 46), Localize("Demos"), FontIcon::FILM) || CheckHotKey(KEY_D))
		NewPage = CMenus::PAGE_DEMOS;
	if(Action(1, Row(359, W * .83f, 46), Localize("Settings"), FontIcon::GEAR) || CheckHotKey(KEY_S))
		NewPage = CMenus::PAGE_SETTINGS;
	if(!m_Editing)
		EroRecentServer(GameClient(), Boxes[10]);

	CUIRect Link = Row(532, 252 * S, 28);
	Link.w = 76 * S;
	if(Action(6, Link, Localize("Discord")))
		Client()->ViewLink(Localize("https://ddnet.org/discord"));
	if(!m_Editing && !*g_Config.m_EroHomeButtons)
		for(int I : {0, 1})
		{
			CUIRect Separator{Link.x + (76 + 88 * I) * S, Link.y, 12 * S, Link.h};
			Ui()->DoLabel(&Separator, "/", 13 * S, TEXTALIGN_MC);
		}
	Link.x += 88 * S;
	if(Action(7, Link, Localize("News")) || CheckHotKey(KEY_N))
		NewPage = CMenus::PAGE_NEWS;
	Link.x += 88 * S;
	if(Action(8, Link, Localize("Website")))
		Client()->ViewLink("https://ddnet.org/");
	if(m_Editing)
	{
		TextRender()->TextColor(OldColor);
		TextRender()->TextOutlineColor(Outline);
		const char *Names[] = {"Console", "Settings", "Minimize", "Quit", "Play", "Demos", "Discord", "News", "Website", "Update client", "Recent server"};
		if(m_Drag >= 0 && m_Snap)
		{
			for(float T : {0.f, .5f, 1.f})
			{
				CUIRect{Screen.x + 4 + (Screen.w - 8) * T, Screen.y, 1, Screen.h}.Draw(Theme.m_Accent.WithAlpha(.5f), 0, 0);
				CUIRect{Screen.x, Screen.y + 4 + (Screen.h - 8) * T, Screen.w, 1}.Draw(Theme.m_Accent.WithAlpha(.5f), 0, 0);
			}
		}
		for(int i = 0; i < 11; i++)
		{
			auto B = Boxes[i];
			if(i == 9 || i == 10)
			{
				B.Draw(Tile, IGraphics::CORNER_ALL, 5);
				Ui()->DoLabel(&B, Localize(Names[i]), 14, TEXTALIGN_MC);
			}
			if(!ToolsBox.Inside(Mouse) && B.Inside(Mouse) && Ui()->MouseButtonClicked(0))
			{
				m_Drag = m_Selected = i;
				m_Grab = Mouse - vec2(B.x, B.y);
			}
			B.DrawOutline(i == m_Selected ? Theme.m_Accent : Theme.m_Text.WithAlpha(.25f));
		}
		ToolsBox.Draw(Theme.m_Panel.WithAlpha(.99f), IGraphics::CORNER_ALL, 7);
		ToolsBox.Margin(7, &ToolsBox);
		auto Line = [&](float Height = 21.f) {CUIRect R;ToolsBox.HSplitTop(Height,&R,&ToolsBox);ToolsBox.HSplitTop(3,nullptr,&ToolsBox);return R; };
		static CButtonContainer s_Controls[8];
		auto Button = [&](int Id, CUIRect R, const char *Label) { return GameClient()->m_Menus.DoButton_Menu(&s_Controls[Id], Label, 0, &R, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, Tile); };
		CUIRect Left, Right, Center = Line();
		Center.VSplitLeft(22, &Left, &Center);
		Center.VSplitRight(22, &Center, &Right);
		if(Button(0, Left, "<"))
			m_Selected = (m_Selected + 10) % 11;
		if(Button(1, Right, ">"))
			m_Selected = (m_Selected + 1) % 11;
		Ui()->DoLabel(&Center, Localize(Names[m_Selected]), 11, TEXTALIGN_MC);
		auto &Size = m_Draft[m_Selected].m_Scale;
		char aScale[64];
		str_format(aScale, sizeof(aScale), "%s   %d%%", Localize("Scale"), Size);
		auto Label = Line(15);
		Ui()->DoLabel(&Label, aScale, 11, TEXTALIGN_MC);
		auto Rail = Line(15);
		Size = 75 + round_to_int(Ui()->DoScrollbarH(&s_Controls[2], &Rail, (Size - 75) / 65.f) * 65);
		Line().VSplitRight(32, &Left, &Right);
		if(Button(3, Left, Localize(m_Snap ? "Snap enabled" : "Snap disabled")))
			m_Snap = !m_Snap;
		if(Button(4, Right, "↔"))
			m_Right = !m_Right;
		if(Button(5, Line(), Localize("Reset layout")))
			m_Draft = {};
		Line().VSplitMid(&Left, &Right, 3);
		const bool Save = Button(6, Left, Localize("Save")) && Valid;
		const bool Cancel = Button(7, Right, Localize("Cancel")) || Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE);
		if(!Valid)
		{
			auto Hint = Line(13);
			Ui()->DoLabel(&Hint, Localize("Buttons overlap"), 10, TEXTALIGN_MC);
		}
		if(Save || Cancel)
		{
			if(Save && !Cancel)
				str_copy(g_Config.m_EroHomeButtons, EroHome::Serialize(m_Draft).c_str());
			m_Editing = false;
			m_Drag = -1;
			GameClient()->m_Menus.SetShowStart(false);
			GameClient()->m_Menus.SetMenuPage(CMenus::PAGE_SETTINGS);
		}
		TextRender()->TextColor(OldColor);
		TextRender()->TextOutlineColor(Outline);
		return;
	}
	TextRender()->TextColor(OldColor);
	TextRender()->TextOutlineColor(Outline);
	bool UsedEscape = false;
	if(Close || (UsedEscape = Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE)) || CheckHotKey(KEY_Q))
	{
		if(UsedEscape || GameClient()->Editor()->HasUnsavedData() || (GameClient()->CurrentRaceTime() / 60 >= g_Config.m_ClConfirmQuitTime && g_Config.m_ClConfirmQuitTime >= 0))
		{
			GameClient()->m_Menus.ShowQuitPopup();
		}
		else
		{
			Client()->Quit();
		}
	}

	CUIRect VersionUpdate;
	MainView.HSplitBottom(20.0f, nullptr, &VersionUpdate);
	VersionUpdate.VMargin(std::max(12.f, (MainView.w - 380.f) / 2), &VersionUpdate);
#if defined(CONF_AUTOUPDATE)
	CUIRect UpdateButton;
	VersionUpdate.VSplitRight(100.0f, &VersionUpdate, &UpdateButton);
	VersionUpdate.VSplitRight(10.0f, &VersionUpdate, nullptr);

	char aBuf[128];
	const IUpdater::EUpdaterState State = Updater()->GetCurrentState();
	const bool NeedUpdate = GameClient()->m_TClient.NeedUpdate();

	if(State == IUpdater::CLEAN && NeedUpdate)
	{
		static CButtonContainer s_VersionUpdate;
		if(GameClient()->m_Menus.DoButton_Menu(&s_VersionUpdate, Localize("Update now"), 0, &UpdateButton, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 5.0f, 0.0f, Tile))
		{
			Updater()->InitiateUpdate();
		}
	}
	else if(State == IUpdater::NEED_RESTART)
	{
		static CButtonContainer s_VersionUpdate;
		if(GameClient()->m_Menus.DoButton_Menu(&s_VersionUpdate, Localize("Restart"), 0, &UpdateButton, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 5.0f, 0.0f, Tile))
		{
			Client()->Restart();
		}
	}
	else if(State >= IUpdater::GETTING_MANIFEST && State < IUpdater::NEED_RESTART)
	{
		Ui()->RenderProgressBar(UpdateButton, Updater()->GetCurrentPercent() / 100.0f);
	}

	if(State == IUpdater::CLEAN && NeedUpdate)
	{
		str_format(aBuf, sizeof(aBuf), Localize("TClient %s is out!"), GameClient()->m_TClient.m_aVersionStr);
		TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
	}
	else if(State == IUpdater::CLEAN)
	{
		aBuf[0] = '\0';
	}
	else if(State >= IUpdater::GETTING_MANIFEST && State < IUpdater::NEED_RESTART)
	{
		char aCurrentFile[64];
		Updater()->GetCurrentFile(aCurrentFile, sizeof(aCurrentFile));
		str_format(aBuf, sizeof(aBuf), Localize("Downloading %s:"), aCurrentFile);
	}
	else if(State == IUpdater::FAIL)
	{
		str_copy(aBuf, Localize("Update failed! Check log…"));
		TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
	}
	else if(State == IUpdater::NEED_RESTART)
	{
		str_copy(aBuf, Localize("DDNet Client updated!"));
		TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
	}
	Ui()->DoLabel(&VersionUpdate, aBuf, 14.0f, TEXTALIGN_ML);
	TextRender()->TextColor(TextRender()->DefaultTextColor());
#elif defined(CONF_INFORM_UPDATE)
	if(str_comp(Client()->LatestVersion(), "0") != 0 && false)
	{
		CUIRect DownloadButton;
		VersionUpdate.VSplitRight(100.0f, &VersionUpdate, &DownloadButton);
		VersionUpdate.VSplitRight(10.0f, &VersionUpdate, nullptr);

		static CButtonContainer s_DownloadButton;
		if(GameClient()->m_Menus.DoButton_Menu(&s_DownloadButton, Localize("Download"), 0, &DownloadButton, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 5.0f, 0.0f, Tile))
		{
			Client()->ViewLink("https://ddnet.org/downloads/");
		}

		char aBuf[64];
		str_format(aBuf, sizeof(aBuf), Localize("DDNet %s is out!"), Client()->LatestVersion());
		SLabelProperties UpdateLabelProps;
		UpdateLabelProps.SetColor(ColorRGBA(1.0f, 0.4f, 0.4f, 1.0f));
		Ui()->DoLabel(&VersionUpdate, aBuf, 14.0f, TEXTALIGN_ML, UpdateLabelProps);
	}
#endif

	if(NewPage != -1)
	{
		GameClient()->m_Menus.SetShowStart(false);
		GameClient()->m_Menus.SetMenuPage(NewPage);
	}
}

bool CMenusStart::CheckHotKey(int Key) const
{
	return !m_Editing && !Input()->ShiftIsPressed() && !Input()->ModifierIsPressed() && !Input()->AltIsPressed() && // no modifier
	       Input()->KeyPress(Key) &&
	       !GameClient()->m_GameConsole.IsActive();
}

#include <base/io.h>
#include <cstring>
#include <engine/storage.h>
#include <engine/image.h>

namespace EroBg
{
	struct Photo
	{
		IGraphics::CTextureHandle m_Tex;
		float m_Ratio = 1;
	};
	static Photo s_Images[4];
	static IGraphics::CTextureHandle s_Atlas, s_Views, s_Background;
	static bool s_Present[4];
	static int s_Loaded = -1;
	static constexpr const char *s_Files[] = {"ero_bg_flow.png", "ero_bg_sakura.png", "ero_bg_moon.png", "ero_bg_bloom.png"};
	static char *Data(int I)
	{
		char *Slots[] = {g_Config.m_EroImage0, g_Config.m_EroImage1, g_Config.m_EroImage2, g_Config.m_EroImage3};
		return Slots[I];
	}
	static void File(int I, char *Out) { str_format(Out, 64, "ero_custom_%d.png", I); }
	const char *Name(int Id)
	{
		const char *Labels[] = {"Ero Flow", "Sakura Night", "Moon Valley", "Midnight Bloom", Localize("Solid color"), "Ero Market"};
		static constexpr const char *s_ViewsNames[] = {"Sakura Dawn", "Moon Garden", "Crimson Eclipse", "Aurora Veil", "Silent Ocean", "Lotus Dream", "Frost Valley", "Obsidian Flow"};
		if(Landscape(Id))
			return s_ViewsNames[Id - 7];
		const char *Photos[] = {"PNG 01", "PNG 02", "PNG 03", "PNG 04"};
		return PhotoSlot(Id) ? Photos[Id - 15] : Labels[Id >= 0 && Id <= 5 ? Id : 0];
	}
	bool Available(int Id)
	{
		return PhotoSlot(Id) ? s_Present[Id - 15] : BuiltIn(Id) || Id == 4 || (Id == 5 && EroMarketHasBackdrop());
	}
	void Save()
	{
		int Id = g_Config.m_EroHomeScene;
		if(PhotoSlot(Id))
			str_format(Data(Id - 15), 96, "%d %d %d %d %d %d %d", g_Config.m_EroBgLight, g_Config.m_EroBgShade, g_Config.m_EroBgOpacity, g_Config.m_EroBgZoom, g_Config.m_EroBgX, g_Config.m_EroBgY, g_Config.m_EroBgFit);
	}
	void Select(int Id)
	{
		g_Config.m_EroHomeScene = Id;
		if(!PhotoSlot(Id))
			return;
		unsigned L, D, A, Z, X, Y, F;
		if(sscanf(Data(Id - 15), "%3u %3u %3u %3u %3u %3u %3u", &L, &D, &A, &Z, &X, &Y, &F) != 7 || L < 10 || L > 150 || D > 100 || A > 100 || Z < 50 || Z > 200 || X > 100 || Y > 100 || F > 2)
		{
			L = A = Z = 100;
			D = F = 0;
			X = Y = 50;
		}
		g_Config.m_EroBgLight = L;
		g_Config.m_EroBgShade = D;
		g_Config.m_EroBgOpacity = A;
		g_Config.m_EroBgZoom = Z;
		g_Config.m_EroBgX = X;
		g_Config.m_EroBgY = Y;
		g_Config.m_EroBgFit = F;
	}
	bool Import(CGameClient *G, int Slot, const char *Path)
	{
		if(Slot < 0 || Slot >= 4 || s_Images[Slot].m_Tex.IsValid() || (Path && s_Present[Slot]))
			return false;
		char Dest[64];
		File(Slot, Dest);
		auto *S = G->Storage();
		if(Path && S->FileExists(Dest, IStorage::TYPE_SAVE))
			return false;
		IOHANDLE In = S->OpenFile(Path ? Path : Dest, IOFLAG_READ, Path ? IStorage::TYPE_ABSOLUTE : IStorage::TYPE_SAVE);
		if(!In)
			return false;
		auto Len = io_length(In);
		if(Len < 33 || Len > 12 * 1024 * 1024)
		{
			io_close(In);
			return false;
		}
		std::vector<unsigned char> Bytes(Len);
		auto Count = io_read(In, Bytes.data(), Len);
		io_close(In);
		if(Count != Len || memcmp(Bytes.data(), "\x89PNG\r\n\x1a\n", 8) || memcmp(Bytes.data() + 12, "IHDR", 4))
			return false;
		auto Dim = [&](int Offset) {unsigned V=0;for(int J=0;J<4;J++)V=256*V+Bytes[Offset+J];return V; };
		unsigned W = Dim(16), H = Dim(20);
		if(!W || !H || W > 4096 || H > 4096 || W * H > 4194304)
			return false;
		CImageInfo Img;
		if(!G->Graphics()->LoadPng(Img, Bytes.data(), Bytes.size(), Dest))
			return false;
		if(Img.m_Width != W || Img.m_Height != H)
		{
			Img.Free();
			return false;
		}
		auto Tex = G->Graphics()->LoadTextureRawMove(Img, 0, Dest);
		if(!Tex.IsValid() || Tex.IsNullTexture())
			return false;
		if(Path)
		{
			const char *Temp = "ero_import.tmp";
			IOHANDLE Out = S->OpenFile(Temp, IOFLAG_WRITE, IStorage::TYPE_SAVE);
			bool Ok = Out && io_write(Out, Bytes.data(), Count) == Count;
			if(Out && io_close(Out))
				Ok = false;
			if(!Ok || !S->RenameFile(Temp, Dest, IStorage::TYPE_SAVE))
			{
				S->RemoveFile(Temp, IStorage::TYPE_SAVE);
				G->Graphics()->UnloadTexture(&Tex);
				return false;
			}
			Data(Slot)[0] = 0;
		}
		s_Present[Slot] = true;
		s_Images[Slot] = {Tex, float(W) / H};
		if(Path)
		{
			Select(15 + Slot);
			Save();
		}
		return true;
	}
	void Update(CGameClient *G)
	{
		auto Task = Pending;
		Pending = ETask::NONE;
		if(Task == ETask::MAP)
			G->m_MenuBackground.LoadMenuBackground();
		else if(Task == ETask::REMOVE)
			Remove(G, PendingSlot);
		else if(Task == ETask::IMPORT)
		{
			if(!PendingPath[0] && (G->Client()->State() != IClient::STATE_OFFLINE || !Choose(PendingPath, sizeof(PendingPath))))
				return;
			ImportResult = Import(G, PendingSlot, PendingPath) ? 1 : -1;
			PendingPath[0] = 0;
		}
	}
	void Tick(CGameClient *G)
	{
		static bool Startup = true;
		static double Elapsed = 0;
		static int Mode = -1;
		if(Mode != g_Config.m_EroBgCycle)
		{
			Mode = g_Config.m_EroBgCycle;
			Elapsed = 0;
		}
		bool Due = Startup && Mode == 1;
		Startup = false;
		if(Mode >= 2)
		{
			Elapsed += std::clamp(double(G->Client()->RenderFrameTime()), 0., .5);
			if(Elapsed >= (Mode == 2 ? 900 : 1800))
			{
				Elapsed = 0;
				Due = true;
			}
		}
		if(!Due)
			return;
		int Candidates[19], Count = 0;
		for(int I = 0; I < 19; ++I)
			if((g_Config.m_EroBgFavorites & (1 << I)) && Available(I) && g_Config.m_EroHomeScene != I)
				Candidates[Count++] = I;
		if(Count)
			Select(Candidates[time_get() % Count]);
	}
	static void Release(CGameClient *G)
	{
		if(s_Background.IsValid() && !s_Background.IsNullTexture())
			G->Graphics()->UnloadTexture(&s_Background);
		s_Background = {};
		if(PhotoSlot(s_Loaded))
		{
			auto &P = s_Images[s_Loaded - 15];
			if(P.m_Tex.IsValid())
				G->Graphics()->UnloadTexture(&P.m_Tex);
			P = {};
		}
		s_Loaded = -1;
	}
	void Init(CGameClient *G)
	{
		s_Flow = G->Graphics()->LoadTexture("ero_flow.png", IStorage::TYPE_ALL);
		for(int i = 0; i < 4; i++)
		{
			char Dest[64];
			File(i, Dest);
			s_Present[i] = G->Storage()->FileExists(Dest, IStorage::TYPE_SAVE);
		}
		Select(Available(g_Config.m_EroHomeScene) ? g_Config.m_EroHomeScene : 0);
	}
	void Shutdown(CGameClient *G)
	{
		Release(G);
		if(s_Flow.IsValid() && !s_Flow.IsNullTexture())
			G->Graphics()->UnloadTexture(&s_Flow);
		if(s_Atlas.IsValid() && !s_Atlas.IsNullTexture())
			G->Graphics()->UnloadTexture(&s_Atlas);
		if(s_Views.IsValid() && !s_Views.IsNullTexture())
			G->Graphics()->UnloadTexture(&s_Views);
		for(auto &P : s_Images)
			if(P.m_Tex.IsValid())
				G->Graphics()->UnloadTexture(&P.m_Tex);
	}
	void Remove(CGameClient *G, int Id)
	{
		if(!PhotoSlot(Id) || !Available(Id))
			return;
		char Dest[64];
		File(Id - 15, Dest);
		if(!G->Storage()->RemoveFile(Dest, IStorage::TYPE_SAVE))
			return;
		if(s_Loaded == Id)
			Release(G);
		s_Present[Id - 15] = false;
		g_Config.m_EroBgFavorites &= ~(1<<Id);
		Data(Id - 15)[0] = 0;
		Select(0);
	}
	static void Weather(IGraphics *G, CUIRect R, float T)
	{
		int Mode = g_Config.m_EroBgEffect;
		// The petal layer follows the season. Explicit rain, stars etc. keep their own mode.
		const int Theme = g_Config.m_TcMenuTheme;
		const bool Seasonal = Mode == 1 && Theme >= 23 && Theme <= 25;
		if(Seasonal)
			Mode = Theme == 23 ? 4 : Theme == 24 ? 6 : 2;
		G->TextureClear();
		G->QuadsBegin();
		constexpr unsigned Colors[] = {0, 0xffbbdc, 0xf5faff, 0xaccaff, 0xffe681, 0xf7ebff, 0xff993a};
		const auto Tint = Seasonal ? EroThemes::Current().m_Accent : ColorRGBA(Colors[Mode]);
		const int Count = (68 * g_Config.m_EroHomeEffects + 99) / 100;
		for(int I = 0; I < Count; I++)
		{
			float Depth = .42f + .22f * (I % 3) + .13f * fmodf(.721f * I, 1.f), P = I * 5.26f + T * (.33f + Depth * .68f);
			float X = fmodf(.5f + I * .618034f, 1.f), Y = fmodf(.31f + I * .371f, 1.f);
			if(Mode < 4 || Mode == 6)
			{
				Y = fmodf(Y + T * Depth * (Mode == 3 ? .88f : .087f), 1.f) * 1.12f - .06f;
				X += Mode == 3 ? -.10f * Y : .05f * sinf(P) + .035f * Y;
			}
			if(Mode == 4)
			{
				X += .03f * sinf(P);
				Y += .04f * cosf(.6f * P);
			}
			X = R.x + X * R.w;
			Y = R.y + Y * R.h;
			float S = Depth * 5.f;
			if(Seasonal && Theme == 24)
				X += R.w * .026f * sinf(2 * P);
			float Alpha = g_Config.m_EroBgAlpha * .01f * Depth * (!g_Config.m_EroReduceFlash && (Mode == 4 || Mode == 5) ? .6f + .4f * sinf(P) : 1);
			G->SetColor(Tint.WithAlpha(Alpha));
			if(Seasonal && Theme != 24)
			{
				// Silver snow crystals or gently rising mint seeds.
				if(Theme == 23)
					Y -= S * sinf(2 * P);
				const float H = S * (Theme == 25 ? .65f : .32f);
				IGraphics::CFreeformItem Spark(X - H, Y, X, Y - S, X, Y + S, X + H, Y);
				G->QuadsDrawFreeform(&Spark, 1);
				continue;
			}
			if(Mode == 1 || Mode == 6)
			{
				vec2 C(X, Y), U = vec2(cosf(P), sinf(P)) * S, V = vec2(-U.y, U.x) * (.46f + .2f * sinf(P * .7f));
				if(Mode == 1)
				{
					// Split tip and two curved lobes tapering towards the stem.
					vec2 Edge = C + U * .62f;
					IGraphics::CFreeformItem Upper(C - U, C - V, Edge, Edge - V * .97f);
					IGraphics::CFreeformItem Lower(C - U, C + V, Edge, Edge + V * .97f);
					IGraphics::CFreeformItem TipA(Edge, Edge - V * .97f, C + U * .86f, C + U * 1.14f - V * .49f);
					IGraphics::CFreeformItem TipB(Edge, Edge + V * .97f, C + U * .86f, C + U * 1.14f + V * .49f);
					G->QuadsDrawFreeform(&Upper, 1);
					G->QuadsDrawFreeform(&TipA, 1);
					G->SetColor(ColorRGBA(0xff8ebfu).WithAlpha(Alpha));
					G->QuadsDrawFreeform(&Lower, 1);
					G->QuadsDrawFreeform(&TipB, 1);
					continue;
				}
				IGraphics::CFreeformItem Leaf(C - U, C - V, C + V, C + U * 1.35f);
				G->QuadsDrawFreeform(&Leaf, 1);
				G->SetColor(ColorRGBA(0xc9511eu).WithAlpha(Alpha));
				IGraphics::CFreeformItem Fold(C - U, C + V, C + U, C + U);
				G->QuadsDrawFreeform(&Fold, 1);
			}
			else if(Mode == 3)
			{
				IGraphics::CFreeformItem Rain(X, Y, X + 1, Y, X - S * .5f, Y + 3 * S, X + 1 - S * .5f, Y + 3 * S);
				G->QuadsDrawFreeform(&Rain, 1);
			}
			else
			{
				IGraphics::CQuadItem Dot(X, Y, S * .68f, S * .68f);
				G->QuadsDrawTL(&Dot, 1);
				if(Mode == 4 && !Seasonal)
				{
					G->SetColor(1, .85f, .42f, Alpha * .19f);
					IGraphics::CQuadItem Halo(X - S, Y - S, 2.7f * S, 2.7f * S);
					G->QuadsDrawTL(&Halo, 1);
				}
			}
		}
		G->QuadsEnd();
	}
	void Draw(CGameClient *G, CUIRect R, int Id, bool Thumb, bool Preview)
	{
		auto *Gr = G->Graphics();
		G->Ui()->ClipEnable(&R);
		static float Time = 0;
		static double Previous = 0;
		// Weather has its own speed and visibility controls, independent of UI transitions.
		const bool Animate = !Thumb && !Preview && G->Client()->State() == IClient::STATE_OFFLINE &&
			!g_Config.m_EroQuiet && g_Config.m_EroBgEffect && g_Config.m_EroHomeEffects && g_Config.m_EroBgAlpha;
		if(Animate)
		{
			double Now = double(time_get()) / time_freq();
			Time += float(std::min(.06, Now - Previous)) * g_Config.m_EroBgSpeed * .01f;
			Previous = Now;
		}

		if(!Available(Id))
			Id = 0;
		if(!Thumb && s_Loaded != Id)
		{
			Release(G);
			s_Loaded = Id;
			if(Id < 4)
				s_Background = Gr->LoadTexture(s_Files[Id], IStorage::TYPE_ALL);
			else if(Landscape(Id))
			{
				char aFile[32];
				str_format(aFile, sizeof(aFile), "ero_view%d.png", Id - 7);
				s_Background = Gr->LoadTexture(aFile, IStorage::TYPE_ALL);
			}
			else if(PhotoSlot(Id) && !s_Images[Id - 15].m_Tex.IsValid())
				Import(G, Id - 15, nullptr);
		}
		R.Draw(EroThemes::Current().m_Back, 0, 0);
		if(BuiltIn(Id) && R.h > 0 && R.w > 0)
		{
			const bool NewView = Landscape(Id);
			auto &Atlas = NewView ? s_Views : s_Atlas;
			if(Thumb && !Atlas.IsValid())
				Atlas = Gr->LoadTexture(NewView ? "ero_views.png" : "ero_scenes.png", IStorage::TYPE_ALL);
			const auto Texture = Thumb ? Atlas : s_Background;
			if(Texture.IsValid() && !Texture.IsNullTexture())
			{
				const float Scale = R.w / R.h / (NewView ? 16.f / 9.f : 1672.f / 941.f);
				const int Columns = NewView ? 4 : 2;
				const int Index = NewView ? Id - 7 : Id;
				const float U = Thumb ? (Index % Columns + .5f) / Columns : .5f;
				const float V = Thumb ? .25f + .5f * (Index / Columns) : .5f;
				const float W = (Thumb ? .492f / Columns : .5f) * std::min(1.f, Scale);
				const float H = (Thumb ? .246f : .5f) * std::min(1.f, 1 / Scale);
				Gr->TextureSet(Texture);
				Gr->QuadsBegin();
				Gr->QuadsSetSubset(U - W, V - H, U + W, V + H);
				IGraphics::CQuadItem Q(R.x, R.y, R.w, R.h);
				Gr->QuadsDrawTL(&Q, 1);
				Gr->QuadsEnd();
				Gr->TextureClear();
			}
		}
		else if(Id == 5)
			EroMarketBackdrop(G, R);
		else if(PhotoSlot(Id) && s_Images[Id - 15].m_Tex.IsValid())
		{
			auto &P = s_Images[Id - 15];
			R.Draw(ColorRGBA(.035f, .03f, .06f), 0, 0);
			float W = R.w, H = R.h;
			int Fit = Thumb ? 0 : g_Config.m_EroBgFit;
			if(Fit != 2)
			{
				W = Fit ? std::min(W, H * P.m_Ratio) : std::max(W, H * P.m_Ratio);
				H = W / P.m_Ratio;
			}
			float Zoom = Thumb ? 1 : g_Config.m_EroBgZoom * .01f;
			W *= Zoom;
			H *= Zoom;
			float X = R.x + (R.w - W) * (Thumb ? .5f : g_Config.m_EroBgX * .01f), Y = R.y + (R.h - H) * (Thumb ? .5f : g_Config.m_EroBgY * .01f);
			float L = Thumb ? 1 : g_Config.m_EroBgLight * .01f;
			Gr->TextureSet(P.m_Tex);
			Gr->QuadsBegin();
			Gr->SetColor(std::min(L, 1.f), std::min(L, 1.f), std::min(L, 1.f), Thumb ? 1 : g_Config.m_EroBgOpacity * .01f);
			IGraphics::CQuadItem Q(X, Y, W, H);
			Gr->QuadsDrawTL(&Q, 1);
			Gr->QuadsEnd();
			Gr->TextureClear();
			if(L > 1)
				CUIRect{X, Y, W, H}.Draw(ColorRGBA(1, 1, 1, (L - 1) * g_Config.m_EroBgOpacity * .01f), 0, 0);
			if(!Thumb)
				R.Draw(ColorRGBA(0, 0, 0, g_Config.m_EroBgShade * .01f), 0, 0);
		}
		if(Animate)
			Weather(Gr, R, Time);
		G->Ui()->ClipDisable();
	}
}
#if defined(CONF_FAMILY_WINDOWS)
#undef NOGDI
#include <windows.h>

#include <commdlg.h>

namespace EroUpdates
{
	static HANDLE s_Read, s_Write;
	static void Close()
	{
		if(s_Read)
			CloseHandle(s_Read);
		if(s_Write)
			CloseHandle(s_Write);
		s_Read = s_Write = nullptr;
	}

	// If the helper cannot start, it cannot write its own diagnostics.
	static void LogLaunchFailure(DWORD Error)
	{
		log_error("ero-updater", "Cannot start EroUpdater.exe (Windows error %lu)", Error);
		wchar_t aLog[4096];
		const DWORD Length = GetEnvironmentVariableW(L"LOCALAPPDATA", aLog, std::size(aLog));
		if(!Length || Length > std::size(aLog) - 32)
			return;
		wcscat(aLog, L"\\EroClient");
		CreateDirectoryW(aLog, nullptr);
		wcscat(aLog, L"\\updater.log");
		HANDLE File = CreateFileW(aLog, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if(File == INVALID_HANDLE_VALUE)
			return;
		LARGE_INTEGER Size;
		if(GetFileSizeEx(File, &Size) && Size.QuadPart < 65536)
		{
			char aLine[96];
			str_format(aLine, sizeof(aLine), "%lld START_FAILED win32=%lu\n", (long long)time_timestamp(), Error);
			DWORD Written;
			WriteFile(File, aLine, str_length(aLine), &Written, nullptr);
		}
		CloseHandle(File);
	}

	static EState StartHelper(bool Manual)
	{
		wchar_t aPath[4096];
		const DWORD Length = GetModuleFileNameW(nullptr, aPath, std::size(aPath));
		if(!Length || Length >= std::size(aPath))
			return START_FAILED;
		auto *pSlash = wcsrchr(aPath, L'\\');
		if(!pSlash || pSlash - aPath + 18 >= (int)std::size(aPath))
			return START_FAILED;
		wcscpy(pSlash + 1, L"EroUpdater.exe");
		wchar_t aArgs[256];
		swprintf(aArgs, std::size(aArgs), L"EroUpdater.exe %lu %hs%ls", GetCurrentProcessId(), CLIENT_RELEASE_VERSION, Manual ? L" manual" : L"");

		// Limit inheritance to two anonymous pipe ends. No command interpreter.
		SECURITY_ATTRIBUTES Security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
		HANDLE aChild[2]{};
		bool Started = false;
		DWORD Error = 0;
		if(CreatePipe(&aChild[0], &s_Write, &Security, 0) &&
			CreatePipe(&s_Read, &aChild[1], &Security, 0) &&
			SetHandleInformation(s_Read, HANDLE_FLAG_INHERIT, 0) &&
			SetHandleInformation(s_Write, HANDLE_FLAG_INHERIT, 0))
		{
			STARTUPINFOEXW Startup{};
			Startup.StartupInfo.cb = sizeof(Startup);
			Startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
			Startup.StartupInfo.hStdInput = aChild[0];
			Startup.StartupInfo.hStdOutput = Startup.StartupInfo.hStdError = aChild[1];
			SIZE_T Size = 0;
			InitializeProcThreadAttributeList(nullptr, 1, 0, &Size);
			Startup.lpAttributeList = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(HeapAlloc(GetProcessHeap(), 0, Size));
			if(Startup.lpAttributeList && InitializeProcThreadAttributeList(Startup.lpAttributeList, 1, 0, &Size))
			{
				PROCESS_INFORMATION Process{};
				if(UpdateProcThreadAttribute(Startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, aChild, sizeof(aChild), nullptr, nullptr) &&
					CreateProcessW(aPath, aArgs, nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW,
						nullptr, nullptr, &Startup.StartupInfo, &Process))
				{
					CloseHandle(Process.hThread);
					CloseHandle(Process.hProcess);
					Started = true;
				}
				if(!Started)
					Error = GetLastError();
				DeleteProcThreadAttributeList(Startup.lpAttributeList);
			}
			if(Startup.lpAttributeList)
				HeapFree(GetProcessHeap(), 0, Startup.lpAttributeList);
		}
		for(auto Handle : aChild)
			if(Handle)
				CloseHandle(Handle);
		if(Started)
			return CHECKING;
		Close();
		LogLaunchFailure(Error);
		return Error == ERROR_FILE_NOT_FOUND || Error == ERROR_PATH_NOT_FOUND ? MISSING_HELPER : START_FAILED;
	}

	void Launch(bool Manual)
	{
		if(!CanCheck())
			return;
		Close();
		s_Length = 0;
		s_State = CHECKING;
		try
		{
			s_Start = std::async(std::launch::async, StartHelper, Manual);
		}
		catch(const std::system_error &)
		{
			s_State = START_FAILED;
		}
	}

	bool Send(char Code)
	{
		DWORD Written;
		if(s_Write && WriteFile(s_Write, &Code, 1, &Written, nullptr) && Written == 1)
			return true;
		s_State = FAILED;
		Close();
		return false;
	}

	void Poll()
	{
		// The worker owns both pipe handles until get() synchronizes with it.
		if(s_Start.valid())
		{
			if(s_Start.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
				return;
			s_State = s_Start.get();
		}
		if(!s_Read)
			return;
		DWORD Available;
		if(!PeekNamedPipe(s_Read, nullptr, 0, nullptr, &Available, nullptr))
		{
			if(s_State == CHECKING || s_State == RETRYING || s_State == OFFER || s_State == FETCHING || s_State == VERIFYING || s_State == READY)
				s_State = FAILED;
			Close();
			return;
		}
		if(!Available)
			return;
		char aData[512];
		DWORD Read;
		if(!ReadFile(s_Read, aData, std::min<DWORD>(Available, sizeof(aData)), &Read, nullptr))
			return;
		static char s_aLine[80];
		for(DWORD i = 0; i < Read; ++i)
		{
			if(aData[i] != '\n')
			{
				if(s_Length < sizeof(s_aLine) - 1)
					s_aLine[s_Length++] = aData[i];
				continue;
			}
			s_aLine[s_Length] = 0;
			s_Length = 0;
			if(str_startswith(s_aLine, "LOCK ") || str_startswith(s_aLine, "OFFER "))
			{
				s_State = s_aLine[0] == 'L' ? LOCKED : OFFER;
				str_copy(s_aVersion, s_aLine + (s_State == LOCKED ? 5 : 6));
			}
			else if(!str_comp(s_aLine, "CURRENT"))
				s_State = CURRENT_VERSION;
			else if(!str_comp(s_aLine, "RETRY"))
				s_State = RETRYING;
			else if(!str_comp(s_aLine, "DOWNLOAD"))
				s_State = DOWNLOAD_FAILED;
			else if(!str_comp(s_aLine, "NETWORK"))
				s_State = NO_NETWORK;
			else if(!str_comp(s_aLine, "SIGNATURE"))
				s_State = BAD_SIGNATURE;
			else if(!str_comp(s_aLine, "METADATA"))
				s_State = BAD_METADATA;
			else if(!str_comp(s_aLine, "DENIED"))
				s_State = ACCESS_DENIED;
			else if(str_startswith(s_aLine, "LIMIT "))
			{
				s_Reset = std::strtoll(s_aLine + 6, nullptr, 10);
				s_State = RATE_LIMIT;
			}
			else if(!str_comp(s_aLine, "ERROR"))
				s_State = FAILED;
			else if(s_State == FETCHING && !str_comp(s_aLine, "VERIFY"))
				s_State = VERIFYING;
			else if(s_State == VERIFYING && !str_comp(s_aLine, "READY"))
				s_State = READY;
			else if(s_State == FETCHING)
				s_Percent = std::clamp(str_toint(s_aLine), 0, 100);
		}
	}
}
#endif
bool EroBg::Choose(char *Path, int Size)
{
#if defined(CONF_FAMILY_WINDOWS)
	wchar_t Buf[4096] = {};
	OPENFILENAMEW Dialog{};
	Dialog.lStructSize = sizeof(Dialog);
	Dialog.lpstrFile = Buf;
	Dialog.nMaxFile = 4096;
	Dialog.lpstrFilter = L"PNG\0*.png\0\0";
	Dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
	return GetOpenFileNameW(&Dialog) && WideCharToMultiByte(CP_UTF8, 0, Buf, -1, Path, Size, nullptr, nullptr) > 0;
#else
	return false;
#endif
}
