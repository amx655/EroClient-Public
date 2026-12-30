#include <engine/shared/ero_typography.h>
#include "ero_widgets.h"
#include "ero_hud_draft.h"
#include "ero_friends.h"
#include "ero_credits.h"
#include <game/client/animstate.h>
#include "ero_settings_memory.h"
#include "tclient/translate.h"
#include "ero_network_settings.h"
#include <engine/shared/ero_antiping.h>
#include "ero_lab.h"
#include "ero_input.h"
#include "ero_gores.h"
#include <base/time.h>
#include "ero_optimizer.h"
#include <SDL_cpuinfo.h>
#include <game/client/components/ero_friends.h>
#include "ero_experience.h"
#include "ero_session.h"
#include "ero_team.h"
#include "key_binder.h"
/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "ero_chat_layout.h"
#include "ero_performance.h"
#include "sounds.h"
#include "ero_backgrounds.h"
#include <engine/font_icons.h>
#include <game/version.h>
#include "ero_sakura.h"
#include "menus.h"

#include "ero_themes.h"
#include "ero_browser_style.h"

#include <base/dbg.h>
#include <base/math.h>
#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>
#include "ero_freeze.h"

#include <game/client/components/menu_background.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#if defined(CONF_FAMILY_WINDOWS)
namespace EroUpdates
{
	void Launch(bool Manual);
	void Poll();
	bool CanCheck();
	const char *Status();
}
#endif

void CMenus::SetNeedSendInfo()
{
	if(m_Dummy)
		m_NeedSendDummyinfo = true;
	else
		m_NeedSendinfo = true;
}

void CMenus::RenderSettings(CUIRect MainView)
{
	// render background
	CUIRect Button, TabBar, RestartBar;
	MainView.VSplitRight(120.0f, &MainView, &TabBar);
	MainView.Draw(EroThemes::Current().m_Back.WithAlpha(1), IGraphics::CORNER_B, 10.0f);
	MainView.Margin(g_Config.m_UiSettingsPage == SETTINGS_ERO ? 7.f : 20.f, &MainView);

	const bool NeedRestart = m_NeedRestartGraphics || m_NeedRestartSound || m_NeedRestartUpdate;
	if(NeedRestart)
	{
		MainView.HSplitBottom(20.0f, &MainView, &RestartBar);
		MainView.HSplitBottom(10.0f, &MainView, nullptr);
	}

	const char *apTabs[SETTINGS_LENGTH] = {
		Localize("Language"),
		Localize("General"),
		Localize("Player"),
		Client()->IsSixup() ? "Tee 0.7" : Localize("Tee"),
		Localize("Appearance"),
		Localize("Controls"),
		Localize("Graphics"),
		Localize("Sound"),
		Localize("DDNet"),
		Localize("Assets"),
		TCLocalize("TClient"), // TClient
		Localize("Profiles"), // TClient
		Localize("Configs"), // TClient
		Localize("Credits"), "EroClient", Localize("Ero Credits")};
	// Folder keys are independent of localized labels and navigation order.
	static const char *const apFolders[12][8] = {
		{"Themes", "Backgrounds", "Screen", "Interface", "Accessibility", "Fonts"},
		{"Input and Fast Input", "AntiPing and Auto Margin", "Subtick Aiming", "Ero Gores Mode", "Snap Tap and debounce", "Better Spectator", "Camera"},
		{"Appearance", "Chat translation", "Chat interaction"},
		{"Monitoring HUD", "Diagnostics and BlackBox", "Optimization", "Benchmark and profiler", "Network Monitor"},
		{"Team panel", "Notifications", "Map", "Entities", "Players", "Effects"},
		{"Statistics", "Map history", "Run Review"},
		{"Players", "Map", "Effects", "TAB"},
		{"Profiles", "Import settings", "Backups"},
		{"Volume", "My sound", "Background music", "Interface sounds"},
		{"HUD elements", "Configure HUD", "Ero Notifications"},
		{"Recovery", "Error diagnostics"},
		{"Feature guides", "Ero Friends", "Performance", "Market", "Chat translation", "Network Monitor", "AntiPing", "Input"}};
	// Positive IDs retain the original Ero pages and their scroll memory.
	// Native pages use -(page + 1). No new configuration format is needed.
	struct CCategory
	{
		const char *m_pName;
		const char *m_pIcon;
		int m_aPrimary[9];
		int m_aAdvanced[14];
	};
	static constexpr CCategory s_aCategories[] = {
		{"Visual design", "\uF53F", {1, 2, 4, 3, 5, 6}, {61, 62, 63}},
		{"Game", "\uF11B", {11, 14, 16, 17}, {12, 13, 15}},
		{"HUD", "\uF0B2", {91, 64, 93}, {}},
		{"Performance", "\uF201", {31, 32}, {33, 34}},
		{"Communication", "\uF075", {21, 22, 112}, {}},
		{"Sound", "\uF028", {81, 82}, {}},
		{"Profiles", "\uF007", {71, 72, 51, 52, 53}, {}},
		{"System", "\uF013", {101, 23, 111}, {}},
		{"World visuals", "\uF06E", {43, 44, 45, 46}, {}},
	};
	// Retain saved page numbers and old search destinations without duplicate tabs.
	auto Canonical = [](int Id) {
		switch(Id)
		{
		case 35: return 32;
		case 41:
		case 42:
		case 95: return 93;
		case 73:
		case 102: return 101;
		case 83:
		case 84: return 81;
		case 92:
		case 94: return 91;
		default: return Id >= 113 && Id <= 118 ? 111 : Id;
		}
	};
	auto CategoryOf = [&](int Id, bool *pAdvanced = nullptr) {
		Id = Canonical(Id);
		for(int i = 0; i < 9; ++i)
			for(bool More : {false, true})
			{
				const int *p = More ? s_aCategories[i].m_aAdvanced : s_aCategories[i].m_aPrimary;
				for(; *p; ++p)
					if(*p == Id)
					{
						if(pAdvanced)
							*pAdvanced = More;
						return i;
					}
			}
		return 0;
	};
	auto RouteHint = [](int Id) -> const char * {
		switch(Id)
		{
		case 1: return Localize("Star a palette to keep it in Favorites.");
		case 2: return Localize("Choose a scene or adjust how a local image fits.");
		case 3: return Localize("Compare aspect ratios before changing the game view.");
		case 4: return Localize("Tune menu density and motion without changing gameplay.");
		case 5: return Localize("Filters affect UI colors only. Reduced flashes disable pulses and fades.");
		case 11: return Localize("Use the offline tester to check key responses.");
		case 12: return Localize("Extra prediction margin may add latency.");
		case 13: return Localize("Check aim timing on a practice map first.");
		case 14: return Localize("Check server rules before using optional input modes.");
		case 15: return Localize("Debounce filters repeated presses. Releases still pass through.");
		case 17: return Localize("Visual offset only. Requires server zoom permission.");
		case 16: return Localize("Press once to open or close. Use arrows and Enter to select.");
		case 21: return Localize("Drag the preview to position Ero Chat.");
		case 22: return Localize("Translation sends text to the selected service. Use a trusted endpoint.");
		case 23: return Localize("Check key conflicts before assigning a shortcut.");
		case 31: return Localize("Prediction time and server ping are different measurements.");
		case 32: return Localize("Inspect recent spikes before changing graphics settings.");
		case 33: return Localize("Compare proposed changes with current values before applying.");
		case 34: return Localize("Use the same map, resolution and renderer for repeatable comparisons.");
		case 35: return Localize("Sample age indicates when the last measurement arrived.");
		case 41: return Localize("Use the HUD editor to move the team panel.");
		case 42: return Localize("Choose when to show team alerts.");
		case 43: return Localize("Map colors");
		case 44: return Localize("Tile opacity");
		case 45: return Localize("Player visibility");
		case 46: return Localize("Particle density");
		case 51: return Localize("Review activity from the current session.");
		case 52: return Localize("Select a map to inspect previous sessions.");
		case 53: return Localize("Review a run using available session data.");
		case 61: return Localize("Preview player labels before applying changes.");
		case 62: return Localize("Preview map details with the current palette.");
		case 63: return Localize("Compare effects before applying changes.");
		case 64: return Localize("Choose how the scoreboard appears while TAB is held.");
		case 71: return Localize("Select a profile to inspect differences before applying.");
		case 72: return Localize("Review supported settings before importing.");
		case 73: return Localize("Back up the current layout before restoring another one.");
		case 81: return Localize("Master volume affects both game and interface sounds.");
		case 82: return Localize("Preview a sound before assigning it to an event.");
		case 83: return Localize("Change the menu music level independently.");
		case 84: return Localize("Test interface cues and mute individual categories.");
		case 91: return Localize("Select a widget to resize it. Connect to edit positions in game.");
		case 93: return Localize("Desktop alerts require system notifications.");
		case 101: return Localize("Inspect differences before confirming a module reset.");
		case 102: return Localize("Check local files and settings for problems.");
		case 111: return Localize("Search guides by feature name.");
		case 112: return Localize("Review friend features and privacy options.");
		case 113: return Localize("Learn how to interpret frame and network samples.");
		case 114: return Localize("Review asset installation and recovery steps.");
		case 115: return Localize("Review what gets sent to the translation service.");
		case 116: return Localize("Learn how to read network variation.");
		case 117: return Localize("Compare smoothing and prediction options.");
		case 118: return Localize("Review input settings and the offline tester.");
		default: return "";
		}
	};
	auto RouteTitle = [&](int Id) -> const char * {
		Id = Canonical(Id);
		switch(Id)
		{
		case 23: return Localize("Key bindings");
		case 31: return Localize("Monitoring");
		case 32: return Localize("Diagnostics");
		case 51: return Localize("Session");
		case 81: return Localize("Sound");
		case 82: return Localize("Sound packs");
		case 91: return Localize("HUD");
		case 93: return Localize("Notifications");
		case 21: return Localize("Chat");
		case 111: return Localize("Guide");
		default: return Id < 0 ? apTabs[-Id - 1] : Localize(apFolders[Id / 10][Id % 10 - 1]);
		}
	};
	int &SavedSection = EroMemory::Index(EroMemory::SECTION, 12);
	int &SavedFolder = EroMemory::Index(EroMemory::FOLDER, 119);
	if(SavedSection == 1)
	{
		SavedSection = 0;
		SavedFolder = 2;
	}
	static bool s_NetworkDetails = false;
	static int s_GuideTopic = 0;
	if(SavedFolder == 35)
		s_NetworkDetails = true;
	if(SavedFolder >= 113 && SavedFolder <= 118)
		s_GuideTopic = SavedFolder;
	if(Canonical(SavedFolder) != SavedFolder)
	{
		SavedFolder = Canonical(SavedFolder);
		SavedSection = SavedFolder / 10;
	}
	const int RouteSection = SavedSection == 12 ? 1 : SavedSection;
	const int RouteSlot = SavedFolder - RouteSection * 10 - 1;
	if(RouteSlot < 0 || RouteSlot >= 8 || !apFolders[RouteSection][RouteSlot])
		SavedFolder = RouteSection * 10 + 1;
	const int RouteId = SavedFolder;
	bool ShowAdvanced = false;
	const int ActiveGroup = CategoryOf(RouteId, &ShowAdvanced);
	const auto &GroupInfo = s_aCategories[ActiveGroup];
	const auto NavTheme = EroBrowserStyle::Palette();
	const ColorRGBA NavBackground = EroThemes::Current().m_Panel.WithAlpha(1);
	const auto OldText = TextRender()->GetTextColor();
	auto FitLabel = [&](CUIRect R, const char *pText, float Size, int Align) {
		const float Width = TextRender()->TextWidth(Size, pText);
		Ui()->DoLabel(&R, pText, Size * std::min(1.f, std::max(1.f, R.w - 4) / std::max(1.f, Width)), Align);
	};
	auto NavButton = [&](CButtonContainer *pId, CUIRect R, const char *pText, bool Active, const char *pIcon = nullptr) {
		const CUIRect Hit = R;
		const auto Fill = EroBrowserStyle::SettingsSegment(Ui(), pId, R, Active);
		TextRender()->TextColor(EroBrowserStyle::SettingsInk(NavTheme.m_Text, Fill));
		if(pIcon)
		{
			CUIRect Icon;
			R.VSplitLeft(26, &Icon, &R);
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			Ui()->DoLabel(&Icon, pIcon, 12, TEXTALIGN_MC);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			FitLabel(R, pText, 12, TEXTALIGN_ML);
		}
		else
			FitLabel(R, pText, 11.5f, TEXTALIGN_MC);
		TextRender()->TextColor(OldText);
		return Ui()->DoButtonLogic(pId, 0, &Hit, BUTTONFLAG_LEFT);
	};
	static CButtonContainer s_Results[16], s_Back, s_Next;
	static CLineInputBuffered<96> s_Query;
	static bool s_Search = false;
	static int s_QuickFilter = 0;
	static CButtonContainer s_aFilters[2];
	static char s_aHistory[4][96]{};
	static int s_First = 0;
	static double s_HighlightUntil = 0;
	static int s_HighlightFolder = -1;
	static CButtonContainer s_aSections[9], s_aTabs[140], s_Advanced, s_Close;
	int *s_aLast = &EroMemory::Values[EroMemory::LAST_ROUTE];
	if(g_Config.m_UiSettingsPage == SETTINGS_ERO)
	{
		if(ActiveGroup != 8)
			s_aLast[ActiveGroup] = RouteId;
	}
	auto CloseSearch = [&]() {
		s_Search = false;
		s_Query.Set("");
		s_Query.Deactivate();
		Ui()->SetActiveItem(&s_Close);
		Ui()->SetActiveItem(nullptr);
		s_First = 0;
	};
	auto Navigate = [&](int Id) {
		s_QuickFilter = 0;
		CloseSearch();
		if(Id == 35)
			s_NetworkDetails = true;
		if(Id >= 113 && Id <= 118)
			s_GuideTopic = Id;
		Id = Canonical(Id);
		if(Id > 0)
		{
			const int Target = Id / 10;
			SavedSection = Target == 1 ? 12 : Target;
			SavedFolder = Id;
			if(Target >= 6 && Target != RouteSection)
				EroExperience::Open(Target);
			g_Config.m_UiSettingsPage = SETTINGS_ERO;
		}
		else
			g_Config.m_UiSettingsPage = -Id - 1;
		EroExperience::Feedback(EroExperience::TAB);
	};

	// Preserve the native page selector and the original settings viewport.
	static CButtonContainer s_aTabButtons[SETTINGS_LENGTH], s_SearchButton;
	TabBar.HSplitTop(50.f, &Button, &TabBar);
	Button.Draw(NavBackground, IGraphics::CORNER_BR, 10.f);
	Button.Margin(6, &Button);
	if(g_Config.m_UiSettingsPage != SETTINGS_ERO)
	{
		if(DoButton_MenuTab(&s_SearchButton, Localize("Settings search"), s_Search, &Button, IGraphics::CORNER_ALL))
		{
			if(s_Search)
				CloseSearch();
			else
			{
				s_Search = true;
				Ui()->SetActiveItem(&s_Query);
			}
		}
	}
	else
		Ui()->DoLabel(&Button, Localize("Settings"), 14, TEXTALIGN_MC);
	const int aOrder[] = {SETTINGS_GENERAL, SETTINGS_LANGUAGE, SETTINGS_PLAYER, SETTINGS_TEE, SETTINGS_CONTROLS, SETTINGS_GRAPHICS, SETTINGS_SOUND, SETTINGS_APPEARANCE, SETTINGS_ASSETS, SETTINGS_DDNET, SETTINGS_TCLIENT, SETTINGS_ERO, SETTINGS_PROFILES, SETTINGS_CONFIGS, SETTINGS_CREDITS, SETTINGS_ERO_CREDITS};
	const auto NavInk = EroBrowserStyle::SettingsInk(NavTheme.m_Text, NavBackground);
	const auto SecondaryInk = EroBrowserStyle::SettingsInk(EroThemes::Blend(NavInk, NavBackground, .24f), NavBackground);
	TabBar.Draw(NavBackground, IGraphics::CORNER_ALL, 9);
	TabBar.Margin(5, &TabBar);
	const float RowHeight = std::min(27.f, (TabBar.h - 72.f) / float(SETTINGS_LENGTH));
	for(int Page : aOrder)
	{
		const char *pGroup = nullptr;
		if(Page == SETTINGS_GENERAL)
			pGroup = Localize("Game");
		else if(Page == SETTINGS_APPEARANCE)
			pGroup = Localize("Visual appearance");
		else if(Page == SETTINGS_DDNET)
			pGroup = Localize("Clients");

		if(pGroup)
		{
			TabBar.HSplitTop(24, &Button, &TabBar);
			Button.VSplitLeft(6, nullptr, &Button);
			TextRender()->TextColor(SecondaryInk);
			CUIRect{Button.x, Button.y+1, Button.w-4, .7f}.Draw(SecondaryInk.WithAlpha(.23f), 0, 0);
 Button.y+=1;
 FitLabel(Button, pGroup, 12, TEXTALIGN_ML);
 Button.x+=.38f;
 FitLabel(Button,pGroup,12,TEXTALIGN_ML);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
		}

		TabBar.HSplitTop(RowHeight, &Button, &TabBar);
		Button.HMargin(1, &Button);
		if(-Page - 1 == s_HighlightFolder && EroMotion::Now() < s_HighlightUntil)
			Button.DrawOutline(NavTheme.m_Accent);
		const bool Selected = g_Config.m_UiSettingsPage == Page;
		const float Hover = EroBrowserStyle::Feedback(Ui(), &s_aTabButtons[Page], Button);
		if(Selected || Hover > .01f)
			CUIRect{Button.x + 2, Button.y + 2, 2, Button.h - 4}.Draw(NavTheme.m_Accent.WithAlpha(Selected ? 1.f : Hover * .55f), 0, 0);
		CUIRect Caption;
		Button.VSplitLeft(10, nullptr, &Caption);
		TextRender()->TextColor(NavInk);
		FitLabel(Caption, apTabs[Page], 11, TEXTALIGN_ML);
		TextRender()->TextColor(OldText);
		if(Ui()->DoButtonLogic(&s_aTabButtons[Page], 0, &Button, BUTTONFLAG_LEFT))
		{
			CloseSearch();
			g_Config.m_UiSettingsPage = Page;
		}
	}
	if(s_Search && !Ui()->IsPopupOpen() && Ui()->ConsumeHotkey(CUi::HOTKEY_ESCAPE))
		CloseSearch();
	const bool EroPage = g_Config.m_UiSettingsPage == SETTINGS_ERO;
	if(!Ui()->IsPopupOpen() && Input()->ModifierIsPressed() && Input()->KeyPress(KEY_K))
	{
		Ui()->SetActiveItem(&s_Query);
		s_Search = true;
	}
	if(EroPage)
	{
		CUIRect Side;
		MainView.VSplitLeft(MainView.w < 760 ? 124.f : 151.f, &Side, &MainView);
		MainView.VSplitLeft(8, nullptr, &MainView);
		Side.Draw(NavBackground, IGraphics::CORNER_ALL, 8);
		Side.Margin(5, &Side);
		CUIRect Brand, Version;
		Side.HSplitTop(38, &Brand, &Side);
		EroBg::DrawLogo(Graphics(), Brand.x + 14, Brand.y + 7, 23);
		Brand.VSplitLeft(30, nullptr, &Brand);
		FitLabel(Brand, "EroClient", 15, TEXTALIGN_ML);
		Side.HSplitBottom(24, &Side, &Version);
		FitLabel(Version, CLIENT_RELEASE_VERSION, 10, TEXTALIGN_MC);
		const float Pitch = std::min(36.f, Side.h / 9);
		for(int i : {0, 1, 8, 2, 3, 4, 5, 6, 7})
		{
			Side.HSplitTop(Pitch, &Button, &Side);
			Button.HMargin(2, &Button);
			const auto &Entry = s_aCategories[i];
			if(NavButton(&s_aSections[i], Button, Localize(Entry.m_pName), i == ActiveGroup, Entry.m_pIcon))
				{
					int Target = Entry.m_aPrimary[0];
					for(auto List : {Entry.m_aPrimary, Entry.m_aAdvanced})
						for(; *List; ++List)
							if(i != 8 && *List == s_aLast[i])
								Target = *List;
					Navigate(Target);
				}
		}
	}
	if(EroPage || s_Search)
	{
		CUIRect RouteHeading, Query, Close;
		MainView.HSplitTop(29, &RouteHeading, &MainView);
		RouteHeading.VSplitRight(std::min(410.f, RouteHeading.w * .58f), &RouteHeading, &Query);
		if(EroPage && !s_Search)
		{
			for(int i = 1; i >= 0; --i)
			{
				CUIRect Filter;
				Query.VSplitRight(32, &Query, &Filter);
				Filter.VSplitLeft(4, nullptr, &Filter);
				TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
				const bool Pressed = NavButton(&s_aFilters[i], Filter, i ? "\uF1DE" : FontIcon::STAR, s_QuickFilter == i + 1);
				TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
				if(Pressed)
					s_QuickFilter = s_QuickFilter == i + 1 ? 0 : i + 1;
				if(Ui()->MouseHovered(&Filter) && g_Config.m_EroSmartHints)
					GameClient()->m_Tooltips.DoToolTip(&s_aFilters[i], &Filter, i ? Localize("Changed settings") : Localize("Favorite settings"));
			}
		}
		if(s_Search)
		{
			Query.VSplitRight(34, &Query, &Close);
			Close.VSplitLeft(5, nullptr, &Close);
		}
		if(EroPage)
			EroBrowserStyle::SettingsHeading(Ui(), TextRender(), RouteHeading, GroupInfo.m_pIcon, Localize(GroupInfo.m_pName));
		else
			FitLabel(RouteHeading, Localize("Settings search"), 16, TEXTALIGN_ML);
		s_Query.SetEmptyText(Localize("Search settings   ·   Ctrl+K"));
		if(Ui()->MouseHovered(&Query) && Ui()->MouseButtonClicked(0))
			s_Search = true;
		if(Ui()->DoEditBox(&s_Query, &Query, 12, IGraphics::CORNER_ALL, {}, &NavBackground) && s_Query.GetString()[0])
		{
			s_Search = true;
			s_First = 0;
		}
		if(s_Search && NavButton(&s_Close, Close, "×", true))
			CloseSearch();
		MainView.HSplitTop(6, nullptr, &MainView);
	}
	if(s_Search)
	{
		struct CResult { int Page, Folder, Widget; const char *Title, *Aliases; };
		static const CResult s_aIndex[] = {
#include "ero_search.inc"
		};
		CUIRect Footer;
		MainView.HSplitBottom(28, &MainView, &Footer);
		const char *pQuery = s_Query.GetString();
		const int Limit = std::clamp(int(MainView.h / 29), 1, 15);
		int Count = 0;
		if(!*pQuery)
		{
			MainView.HSplitTop(28, &Button, &MainView);
			Ui()->DoLabel(&Button, Localize("Recent searches"), 12, TEXTALIGN_ML);
			for(int i = 0; i < 4 && s_aHistory[i][0]; ++i)
			{
				MainView.HSplitTop(28, &Button, &MainView);
				if(DoButton_MenuTab(&s_Results[i], s_aHistory[i], false, &Button, IGraphics::CORNER_ALL))
				{
					s_Query.Set(s_aHistory[i]);
					s_First = 0;
				}
			}
		}
		else
		{
			for(const auto &Item : s_aIndex)
			{
				if(!str_utf8_find_nocase(Item.Title, pQuery) && !str_utf8_find_nocase(Item.Aliases, pQuery) && !str_utf8_find_nocase(Localize(Item.Title), pQuery))
					continue;
				const int Slot = Count++ - s_First;
				if(Slot < 0 || Slot >= Limit)
					continue;
				CUIRect Row;
				MainView.HSplitTop(29, &Row, &MainView);
				Row.HMargin(2, &Row);
				char aPath[384];
				const int Id = Item.Folder ? Item.Folder : Item.Page == SETTINGS_ERO ? 1 : -Item.Page - 1;
				str_format(aPath, sizeof(aPath), "%s   /   %s   /   %s", Id < 0 ? "DDNet / TClient" : Localize(s_aCategories[CategoryOf(Id)].m_pName), RouteTitle(Id), Localize(Item.Title));
				if(!NavButton(&s_Results[Slot], Row, aPath, false))
					continue;
				int End = 0;
				while(End < 3 && str_comp(s_aHistory[End], pQuery))
					++End;
				for(int h = End; h > 0; --h)
					str_copy(s_aHistory[h], s_aHistory[h-1]);
				str_copy(s_aHistory[0], pQuery);
				Navigate(Id);
				s_HighlightFolder = Canonical(Id);
				s_HighlightUntil = EroMotion::Now() + 2;
				str_copy(EroWidgets::Highlight, Localize(Item.Title));
				EroWidgets::HighlightUntil = s_HighlightUntil;
				if(Item.Widget >= 0)
					EroWidgets::Selected = Item.Widget;
				return;
			}
			if(!Count)
				Ui()->DoLabel(&MainView, Localize("No results"), 13, TEXTALIGN_MC);
			CUIRect Prev, Next;
			Footer.VSplitMid(&Prev, &Next, 5);
			if(s_First && DoButton_MenuTab(&s_Back, "<", false, &Prev, IGraphics::CORNER_ALL))
				s_First = std::max(0, s_First - Limit);
			if(Count > s_First + Limit && DoButton_MenuTab(&s_Next, ">", false, &Next, IGraphics::CORNER_ALL))
				s_First += Limit;
		}
	}

	if(s_Search)
		return;
	auto OpenHud = [&](int Index) {
		GameClient()->OnRelease();
		GameClient()->m_Controls.ResetInput(g_Config.m_ClDummy);
		GameClient()->m_Controls.m_aInputData[g_Config.m_ClDummy].m_Hook = 0;
		EroWidgets::Begin(Index);
	};
	if(EroPage)
	{
		const int *pTabs = ShowAdvanced ? GroupInfo.m_aAdvanced : GroupInfo.m_aPrimary;
		CUIRect Strip;
		if(pTabs[1])
			MainView.HSplitTop(24, &Strip, &MainView);
		else
			++pTabs;
		for(; *pTabs; ++pTabs)
		{
			const int Id = *pTabs;
			auto *pTab = &s_aTabs[Id + 16];
			const char *pTitle = RouteTitle(Id);
			const float Width = std::clamp(TextRender()->TextWidth(11.5f, pTitle) + 20, 54.f, 210.f);
			if(Strip.w < Width)
			{
				MainView.HSplitTop(3, nullptr, &MainView);
				MainView.HSplitTop(24, &Strip, &MainView);
			}
			Strip.VSplitLeft(Width, &Button, &Strip);
			Button.VSplitRight(4, &Button, nullptr);
			if(NavButton(pTab, Button, pTitle, Id == RouteId))
			{
				Navigate(Id);
			}
			if(g_Config.m_EroSmartHints && Ui()->MouseHovered(&Button))
				GameClient()->m_Tooltips.DoToolTip(pTab, &Button, RouteHint(Id), 254.f);
			if(Id == s_HighlightFolder && EroMotion::Now() < s_HighlightUntil)
				Button.DrawOutline(NavTheme.m_Accent);
		}
		MainView.HSplitTop(6, nullptr, &MainView);
#if defined(CONF_FAMILY_WINDOWS)
		EroUpdates::Poll();
		if(ActiveGroup == 7)
		{
			static CButtonContainer s_CheckUpdates;
			CUIRect Status, Check;
			MainView.HSplitTop(24, &Status, &MainView);
			Status.VSplitLeft(175, &Check, &Status);
			Status.VMargin(6, &Status);
			if(NavButton(&s_CheckUpdates, Check, Localize("Check for updates"), false) && EroUpdates::CanCheck())
				EroUpdates::Launch(true);
			FitLabel(Status, EroUpdates::Status(), 11, TEXTALIGN_ML);
			MainView.HSplitTop(5, nullptr, &MainView);
		}
#endif
	}
	const CUIRect PageBounds = MainView;
	unsigned PageKey = unsigned(g_Config.m_UiSettingsPage) + 1;
	EroMemory::CScope SettingsMemory(g_Config.m_UiSettingsPage);
	if(g_Config.m_UiSettingsPage == SETTINGS_LANGUAGE)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_LANGUAGE);
		RenderLanguageSettings(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_GENERAL)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_GENERAL);
		RenderSettingsGeneral(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_PLAYER)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_PLAYER);
		RenderSettingsPlayer(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_TEE)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_TEE);
		if(Client()->IsSixup())
			RenderSettingsTee7(MainView);
		else
			RenderSettingsTee(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_APPEARANCE)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_APPEARANCE);
		RenderSettingsAppearance(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_CONTROLS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_CONTROLS);
		m_MenusSettingsControls.Render(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_GRAPHICS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_GRAPHICS);
		RenderSettingsGraphics(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_SOUND)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_SOUND);
		RenderSettingsSound(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_DDNET)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_DDNET);
		RenderSettingsDDNet(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_ASSETS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_ASSETS);
		RenderSettingsAssets(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_TCLIENT) // TClient
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_LANGUAGE);
		RenderSettingsTClient(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_ERO)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_GENERAL);

		const double Now = double(time_get()) / time_freq();
		static double s_Last = Now;
		const float Dt = std::clamp(float(Now - s_Last), 0.f, .15f);
		s_Last = Now;
		auto Live = EroThemes::Current();
		const auto OldOutline = TextRender()->GetTextOutlineColor();
		const auto OldInk = TextRender()->GetTextColor();
		TextRender()->TextOutlineColor(0, 0, 0, 0);
		const auto Highlight = Live.m_Accent;
		const auto Back = EroThemes::Current().m_Panel;
		const auto SurfaceBase = EroThemes::Secondary();
		const auto Panel = SurfaceBase.WithAlpha(g_Config.m_EroPanelOpacity * .01f);
		const auto Card = EroThemes::Blend(SurfaceBase, ColorRGBA(0xffffffu), .045f);
		Live.m_Text = EroBrowserStyle::SettingsInk(Live.m_Text, SurfaceBase);
		MainView.Margin(3, &MainView);
		int s_Section = SavedSection == 12 ? 1 : SavedSection;
		auto &Tab = NavButton;
		auto ResetIcon = [&](const void *pId, CUIRect R, const char *pHint) {
			R.VSplitRight(std::min(25.f, R.w), nullptr, &R);
			if(Ui()->MouseHovered(&R))
				GameClient()->m_Tooltips.DoToolTip(pId, &R, pHint);
			return EroBrowserStyle::SettingsReset(Ui(), TextRender(), pId, R);
		};
		auto Feedback = [&](int Id) {if(g_Config.m_EroPerfSounds)EroExperience::Cue(GameClient(),Id,true); };
		auto SessionSound = [&](int Id) {if(EroSession::Sounds)EroExperience::Cue(GameClient(),Id,true); };
		const int MainSection = s_Section;
		auto Line = [&](CUIRect &R, float H = 24.f) {CUIRect Out;R.HSplitTop(H,&Out,&R);R.HSplitTop(5,nullptr,&R);return Out; };
		auto Group = [&](CUIRect R, const char *Title) {
			EroBrowserStyle::SettingsCard(R);
			R.Margin(8, &R);
			auto Head = Line(R, 19);
			EroBrowserStyle::SettingsHeading(Ui(), TextRender(), Head, GroupInfo.m_pIcon, Title);
			return R;
		};
		auto Rail = [&](CUIRect Track, const void *pId, int &V, int Min, int Max) {
			CUIRect L;
			Track.VMargin(7, &L);
			if(Ui()->MouseHovered(&Track))
			{
				Ui()->SetHotItem(pId);
				if(Ui()->MouseButtonClicked(0))
					Ui()->SetActiveItem(pId);
			}
			if(Ui()->CheckActiveItem(pId))
			{
				if(!Ui()->MouseButton(0))
					Ui()->SetActiveItem(nullptr);
				else
					V = Min + round_to_int(std::clamp((Ui()->MouseX() - L.x) / L.w, 0.f, 1.f) * (Max - Min));
			}
			EroBrowserStyle::SettingsRail(L, float(V - Min) / std::max(1, Max - Min), Ui()->MouseHovered(&Track));
		};
		auto Control = [&](CUIRect &R, const char *Title, int &V, int Min, int Max, const char *Suffix = "") {
			auto L = Line(R, 16);
			CUIRect Value;
			L.VSplitRight(50, &L, &Value);
			char Buf[32];
			str_format(Buf, sizeof(Buf), "%d%s", V, Suffix);
			Ui()->DoLabel(&L, Title, 11, TEXTALIGN_ML);
			Ui()->DoLabel(&Value, Buf, 11, TEXTALIGN_MR);
			Rail(Line(R, 12), &V, V, Min, Max);
		};
		auto Choices = [&](CUIRect &R, CButtonContainer *Ids, const char **Labels, int Count, int &Option, int Columns) {
			CUIRect Row;
			for(int i = 0; i < Count; i++)
			{
				if(i % Columns == 0)
					Row = Line(R);
				CUIRect Cell;
				Row.VSplitLeft(R.w / Columns, &Cell, &Row);
				Cell.VMargin(2, &Cell);
				if(Tab(&Ids[i], Cell, Labels[i], Option == i))
					Option = i;
			}
		};
		const auto Theme = EroBrowserStyle::Palette();
		const int Folder = SavedFolder;
		const int Subpage = Folder % 10;
		PageKey = PageKey * 4096u + MainSection * 128u + Folder;
		static int ResetFolder = 0;
		static bool ConfirmHistoryDelete = false;
		if(Folder != 52)
			ConfirmHistoryDelete = false;
		static double LastResetTime = 0;
		if(ResetFolder != Folder)
			ResetFolder = 0;
		if(MainSection == 6)
		{
			static CButtonContainer s_Presence, s_Labels;
			auto Consent = Line(MainView, 24);
			if(EroPresence::Available)
			{
				CUIRect Marks;
				Consent.VSplitMid(&Consent, &Marks, 4);
				if(Tab(&s_Presence, Consent, "Ero Presence", g_Config.m_EroPresence))
					g_Config.m_EroPresence ^= 1;
				if(Tab(&s_Labels, Marks, Localize("Nameplate logo"), g_Config.m_EroPresenceNames))
					g_Config.m_EroPresenceNames ^= 1;
			}
			else
				Ui()->DoLabel(&Consent, Localize("Ero Presence unavailable"), 12, TEXTALIGN_ML);
			GameClient()->m_Tooltips.DoToolTip(&s_Presence, &Consent, Localize("Optional. Sends a temporary session ID, slot and hashes of the server and player details every 20 seconds."));
		}
		auto ConfigureHud = [&](CButtonContainer *pId, CUIRect Row, int Index) {
			const bool Online = Client()->State() == IClient::STATE_ONLINE;
			if(Tab(pId, Row, Localize("Configure HUD"), s_HighlightFolder == 91 && EroMotion::Now() < s_HighlightUntil) && Online)
			{
				OpenHud(Index);
			}
			if(!Online)
				GameClient()->m_Tooltips.DoToolTip(pId, &Row, Localize("Join a game to configure the HUD."));
		};
		if(Folder == 91)
		{
			static CButtonContainer s_EditHud;
			if(EroWidgets::HasDraft() && Client()->State() == IClient::STATE_ONLINE)
			{
				static CButtonContainer Resume;
				if(Tab(&Resume, Line(MainView, 24), Localize("Resume unsaved HUD edits"), false))
				{
					GameClient()->OnRelease();
					ResumeHud();
				}
			}
			ConfigureHud(&s_EditHud, Line(MainView, 30), EroWidgets::Selected);
		}
		if(Folder == 93)
		{
			static CButtonContainer s_TeamKeys;
			if(Tab(&s_TeamKeys, Line(MainView, 22), Localize("Quick messages and bindings"), false))
				Navigate(23);
		}
		if(Folder)
		{
		EroMemory::CScope::Select(EroMemory::FOLDER_PAGE + Folder);
		if(MainSection == 1)
			s_Section = 3;
		else if(Folder == 2)
			s_Section = 1;
		if(MainSection == 3)
		{
			const auto *pLocal = GameClient()->m_Snap.m_pLocalInfo;
			const auto &Net = EroNetwork::g_Live;
			const auto Stamp = time_get_nanoseconds().count() / 1000000;
			const bool Online = Client()->State() == IClient::STATE_ONLINE;
			const float Frame = Client()->RenderFrameTime();
			char aFrame[72] = "FPS —", aPing[32] = "—", aJitter[32] = "—", aStats[192];
			if(Frame > 0 && std::isfinite(Frame))
				str_format(aFrame, sizeof(aFrame), Localize("%.0f FPS · %.2f ms"), 1.f / Frame, Frame * 1000);
			if(Online && pLocal && pLocal->m_Latency >= 0 && pLocal->m_Latency < 999)
				str_format(aPing, sizeof(aPing), Localize("%d ms"), pLocal->m_Latency);
			if(Online && Net.m_Jitter >= 0 && Net.m_Change >= 0 && Stamp >= Net.m_Change && Stamp - Net.m_Change < 2500)
				str_format(aJitter, sizeof(aJitter), Localize("%d ms"), Net.m_Jitter);
			str_format(aStats, sizeof(aStats), "%s     %s %s     %s %s", aFrame, Localize("Ping"), aPing, Localize("Jitter"), aJitter);
			auto Stats = Line(MainView, 18);
			Ui()->DoLabel(&Stats, aStats, 11, TEXTALIGN_ML);
		}
		// Stable IDs, independent of translated labels and display order. Only
		// immediate settings are editable here. Drafts keep their review flow.
		struct CQuick
		{
			int m_Id, m_Page, m_Group;
			const char *m_pName;
			int *m_pValue;
			int m_Default, m_Min, m_Max, m_Bit;
		};
		static const CQuick s_aQuick[] = {
			{0, 0, 0, "Panel opacity", &g_Config.m_EroPanelOpacity, 92, 25, 100, 0},
			{1, 0, 0, "Corner radius", &g_Config.m_EroPanelRadius, 10, 0, 18, 0},
			{2, 0, 0, "Menu width", &g_Config.m_EroHomeWidth, 380, 300, 540, 0},
			{3, 0, 0, "Menu position", &g_Config.m_EroHomePosition, 50, 0, 100, 0},
			{4, 0, 0, "Menu effects", &g_Config.m_EroHomeEffects, 70, 0, 100, 0},
			{5, 1, 1, "Darkening", &g_Config.m_EroBgShade, 0, 0, 100, 0},
			{6, 1, 1, "Background opacity", &g_Config.m_EroBgOpacity, 100, 0, 100, 0},
			{7, 1, 1, "Zoom", &g_Config.m_EroBgZoom, 100, 50, 200, 0},
			{8, 1, 1, "X", &g_Config.m_EroBgX, 50, 0, 100, 0},
			{9, 1, 1, "Y", &g_Config.m_EroBgY, 50, 0, 100, 0},
			{10, 1, 1, "Speed", &g_Config.m_EroBgSpeed, 100, 10, 200, 0},
			{11, 1, 1, "Effect opacity", &g_Config.m_EroBgAlpha, 65, 0, 100, 0},
			{12, 1, 1, "Brightness", &g_Config.m_EroBgLight, 100, 10, 150, 0},
			{13, 2, 2, "Ero Chat", &g_Config.m_EroChat, 0, 0, 1, 0},
			{14, 2, 2, "X", &g_Config.m_EroChatX, 0, 0, 4096, 0},
			{15, 2, 2, "Y", &g_Config.m_EroChatY, 28, 0, 600, 0},
			{16, 2, 2, "Width", &g_Config.m_EroChatWidth, 340, 120, 1200, 0},
			{17, 2, 2, "Height", &g_Config.m_EroChatHeight, 180, 90, 570, 0},
			{18, 2, 2, "Font size", &g_Config.m_EroChatFont, 12, 8, 24, 0},
			{19, 3, 3, "Monitoring", &g_Config.m_EroPerfEnabled, 0, 0, 1, 0},
			{20, 3, 3, "Scale", &g_Config.m_EroPerfScale, 100, 70, 160, 0},
			{21, 3, 3, "HUD opacity", &g_Config.m_EroPerfOpacity, 90, 15, 100, 0},
			{22, 3, 3, "X", &g_Config.m_EroPerfX, 98, 0, 100, 0},
			{23, 3, 3, "Y", &g_Config.m_EroPerfY, 14, 0, 100, 0},
			{24, 3, 3, "Spike threshold", &g_Config.m_EroPerfThreshold, 25, 1, 250, 0},
			{25, 3, 3, "FPS", &g_Config.m_EroPerfMetrics, 127, 0, 127, 1},
			{26, 3, 3, "Ping", &g_Config.m_EroPerfMetrics, 127, 0, 127, 2},
			{27, 3, 3, "Frame time", &g_Config.m_EroPerfMetrics, 127, 0, 127, 4},
			{28, 3, 3, "Average frame time", &g_Config.m_EroPerfMetrics, 127, 0, 127, 8},
			{29, 3, 3, "1% low FPS", &g_Config.m_EroPerfMetrics, 127, 0, 127, 16},
			{30, 3, 3, "Spike count", &g_Config.m_EroPerfMetrics, 127, 0, 127, 32},
			{31, 3, 3, "Frame time graph", &g_Config.m_EroPerfMetrics, 127, 0, 127, 64},
			{32, 3, 4, "Gores · mouse wheel", &g_Config.m_EroGoresMode, 0, 0, 1, 0},
			{33, 3, 4, "Smart Tooltips", &g_Config.m_EroSmartHints, 1, 0, 1, 0},
			{34, 3, 4, "Hook", &g_Config.m_EroInputHook, 5, 0, 25, 0},
			{35, 3, 4, "Jump", &g_Config.m_EroInputJump, 5, 0, 25, 0},
			{36, 3, 4, "Attack", &g_Config.m_EroInputAttack, 5, 0, 25, 0},
			{37, 3, 4, "Movement", &g_Config.m_EroInputMove, 3, 0, 25, 0},
			{38, 4, 5, "Team HUD", &g_Config.m_EroTeamHud, 0, 0, 1, 0},
			{39, 4, 5, "Roster notices", &g_Config.m_EroTeamNotices, 1, 0, 1, 0},
			{40, 4, 5, "Secondary notices", &g_Config.m_EroTeamSecondary, 1, 0, 1, 0},
			{41, 4, 5, "Team sounds", &g_Config.m_EroTeamSounds, 0, 0, 1, 0},
			{42, 4, 5, "X", &g_Config.m_EroTeamX, 2, 0, 100, 0},
			{43, 4, 5, "Y", &g_Config.m_EroTeamY, 43, 0, 100, 0},
			{44, 4, 5, "Scale", &g_Config.m_EroTeamScale, 100, 70, 160, 0},
			{45, 4, 5, "HUD opacity", &g_Config.m_EroTeamOpacity, 87, 15, 100, 0},
			{46, 4, 5, "Team rows", &g_Config.m_EroTeamRows, 6, 2, 12, 0},
			{47, 8, 6, "Ero interface", &g_Config.m_EroUiVolume, 30, 0, 100, 0},
			{48, 8, 6, "Button sounds", &g_Config.m_EroUiClicks, 0, 0, 1, 0},
			{49, 8, 6, "Module alerts", &g_Config.m_EroUiAlerts, 1, 0, 1, 0},
			{50, 8, 6, "Mute interface", &g_Config.m_EroUiMute, 0, 0, 1, 0},
			{51, 8, 6, "Performance+ sounds", &g_Config.m_EroPerfSounds, 0, 0, 1, 0},
			{52, 9, 7, "FPS", &g_Config.m_EroWidgetFramesEnabled, 0, 0, 1, 0},
			{53, 9, 7, "Prediction", &g_Config.m_EroWidgetPredictionEnabled, 0, 0, 1, 0},
			{54, 9, 7, "Ping", &g_Config.m_EroWidgetPingEnabled, 0, 0, 1, 0},
			{55, 9, 7, "Coordinates", &g_Config.m_EroWidgetCoordsEnabled, 0, 0, 1, 0},
			{56, 9, 7, "Timer", &g_Config.m_EroWidgetClockEnabled, 0, 0, 1, 0},
			{57, 9, 7, "Estimated finish", &g_Config.m_EroWidgetEstimateEnabled, 0, 0, 1, 0},
			{58, 9, 7, "Map progress", &g_Config.m_EroWidgetProgressEnabled, 0, 0, 1, 0},
			{59, 9, 7, "Speed", &g_Config.m_EroWidgetSpeedEnabled, 0, 0, 1, 0},
			{60, 9, 7, "Aim angle", &g_Config.m_EroWidgetAngleEnabled, 0, 0, 1, 0},
			{61, 9, 7, "Dummy position", &g_Config.m_EroWidgetDummyEnabled, 0, 0, 1, 0},
			{62, 9, 7, "Local time", &g_Config.m_EroWidgetLocalEnabled, 0, 0, 1, 0},
			{63, 9, 7, "Dummy speed", &g_Config.m_EroWidgetDummySpeedEnabled, 0, 0, 1, 0},
			{64, 9, 7, "Dummy angle", &g_Config.m_EroWidgetDummyAngleEnabled, 0, 0, 1, 0},
			{65, 3, 4, "Better Spectator", &g_Config.m_EroSpectatorPlus, 1, 0, 1, 0},
			{66, 9, 7, "Main menu logo", &g_Config.m_EroMenuLogo, 1, 0, 1, 0},
			{67, 9, 7, "Local time on scoreboard", &g_Config.m_EroTabClock, 1, 0, 1, 0},
			{68, 9, 7, "Show ! above my Tee", &g_Config.m_EroMentionMark, 1, 0, 1, 0},
			{69, 9, 7, "Compact notice", &g_Config.m_EroMentionFlash, 0, 0, 1, 0},
			{70, 9, 7, "Mark size", &g_Config.m_EroMentionSize, 26, 14, 48, 0},
			{71, 9, 7, "Mark duration", &g_Config.m_EroMentionSeconds, 3, 1, 10, 0},
		};
		const char *apGroups[] = {Localize("Interface"), Localize("Menu scenery"), "Ero Chat", Localize("Monitoring"), Localize("Input"), Localize("Team"), Localize("Audio"), Localize("HUD Studio")};
		static CButtonContainer ManageId, ConfirmId, CancelId, StarIds[96], DefaultIds[96], ValueIds[96], GroupIds[8];
		static int PendingReset = -1, PrevSection = -1;
		static double LastSettings = -1;
		if(Now - LastSettings > .3)
			PendingReset = -1;
		LastSettings = Now;
		if(PrevSection != Folder)
			PendingReset = -1;
		PrevSection = Folder;
		const int ManageKey = 32 + MainSection;
		bool Manage = EroMemory::Flag(ManageKey);
		auto AppearanceWidget = [](int Id) {
			if(Id >= 14 && Id <= 18)
				return 13;
			if(Id >= 20 && Id <= 23)
				return 6;
			return Id >= 42 && Id <= 45 ? 7 : -1;
		};
		auto Available = [&](const CQuick &Q) {
			int Target = Q.m_Page * 10 + 1;
			if(Q.m_Page == 0)
				Target = Q.m_Id < 2 ? 1 : Q.m_Id == 4 ? 2 : 4;
			if(Q.m_Page == 1)
				Target = 2;
			if(Q.m_Page == 3 && Q.m_Id >= 32)
				Target = Q.m_Id == 32 ? 14 : Q.m_Id == 33 ? 11 : 15;
			if(Q.m_Page == 4)
				Target = 42;
			if(Q.m_Page == 8)
				Target = 84;
			if(Q.m_Id == 65)
				Target = 16;
			if(Q.m_Id >= 68)
				Target = 93;
			if(Canonical(Target) != Folder)
				return false;
			if((Q.m_Id >= 5 && Q.m_Id <= 9) || Q.m_Id == 12)
				return EroBg::PhotoSlot(g_Config.m_EroHomeScene);
			return true;
		};
		int QuickCount = 0, Pins = 0;
		for(const auto &Q : s_aQuick)
			if(Available(Q))
			{
				++QuickCount;
				Pins += EroMemory::Values[EroMemory::PINS + Q.m_Id] != 0;
			}
		bool ResetNow = false;
		// Statistics and map history have no local defaults. Clearing history is a separate action.
		const bool CanReset = Folder == 33 || Folder == 53 ||
			Folder == 82 || QuickCount || Folder == 3 || Folder == 12 || Folder == 13 ||
			Folder == 22 || Folder == 32 || Folder == 64 || Folder == 81;
		if(CanReset || GroupInfo.m_aAdvanced[0])
		{
			auto Tools = Line(MainView, 24);
			const int Actions = int(CanReset) + int(QuickCount != 0) + int(GroupInfo.m_aAdvanced[0] != 0);
			const float Width = std::min(192.f, (Tools.w - 4 * (Actions - 1)) / Actions);
			if(GroupInfo.m_aAdvanced[0])
			{
				CUIRect More;
				Tools.VSplitRight(Width, &Tools, &More);
				if(CanReset)
					Tools.VSplitRight(4, &Tools, nullptr);
				if(Tab(&s_Advanced, More, ShowAdvanced ? Localize("Basic settings") : Localize("More settings"), ShowAdvanced))
					Navigate(ShowAdvanced ? GroupInfo.m_aPrimary[0] : GroupInfo.m_aAdvanced[0]);
			}
			CUIRect ManageButton;
			if(QuickCount)
			{
				Tools.VSplitLeft(Width, &ManageButton, &Tools);
				Tools.VSplitLeft(4, nullptr, &Tools);
			}
			if(QuickCount && Tab(&ManageId, ManageButton, Localize(Manage ? "Done" : "Manage pins"), Manage))
			{
				s_QuickFilter = 0;
				Manage = !Manage;
				EroMemory::Set(ManageKey, Manage);
				PendingReset = -1;
			}
			if(CanReset)
				Tools.w = Width;
			else
				ResetFolder = 0;
			static CButtonContainer ResetPage, AcceptPage, RejectPage;
			if(ResetFolder != Folder || Now - LastResetTime > 5.0)
			{
				if(CanReset && Tab(&ResetPage, Tools, Localize("Reset section"), false))
				{
					ResetFolder = Folder;
					LastResetTime = Now;
				}
			}
			else
			{
				CUIRect Yes, No;
				Tools.VSplitMid(&Yes, &No, 4);
				if(Tab(&RejectPage, No, Localize("Cancel"), false))
					ResetFolder = 0;
				if(Tab(&AcceptPage, Yes, Localize("Confirm"), true))
				{
					ResetFolder = 0;
					ResetNow = true;
					PendingReset = -1;
					for(const auto &Q : s_aQuick)
						if(Available(Q) && AppearanceWidget(Q.m_Id) < 0)
							*Q.m_pValue = EroMemory::ResetValue(*Q.m_pValue, Q.m_Default, Q.m_Bit);
					switch(Folder)
					{
					case 1: g_Config.m_TcMenuTheme = 0; break;
					case 2:
						g_Config.m_EroBgEffect = g_Config.m_EroBgCycle = 0;
						if(EroBg::PhotoSlot(g_Config.m_EroHomeScene))
							g_Config.m_EroBgFit = 0;
						EroBg::Save();
						EroBg::Select(0);
						break;
					case 3:
						g_Config.m_TcWindowFormat = 6;
						g_Config.m_TcWindowCustomWidth = 1280;
						g_Config.m_TcWindowCustomHeight = 720;
						break;
					case 4:
						g_Config.m_EroHomeDetail = 2;
						g_Config.m_EroTransitions = 1;
						g_Config.m_EroMotionSpeed = 100;
						break;
					case 11:
						g_Config.m_EroInputMode = g_Config.m_TcFastInput = g_Config.m_TcFastInputOthers = 0;
						g_Config.m_TcFastInputAmount = EroInput::g_Options.m_CustomMs = 20;
						for(auto &State : EroInput::g_aState)
							State.m_Adaptive = {};
						break;
					case 12:
						Console()->ExecuteLine("ero_antiping 0", IConsole::CLIENT_ID_UNSPECIFIED);
						EroAntiPing::g_Margin.Enable(false);
						g_Config.m_ClPredictionMargin = 10;
						break;
					case 13: EroInput::g_Options.m_Subtick = 0; break;
					case 14:
						EroGores::RunGuard = 0;
						EroGores::ClickEnabled = 0;
						g_Config.m_EroGoresGun = 0;
						EroGores::Click = {};
						break;
					case 15:
						EroInput::g_Options.m_Snap = EroInput::g_Options.m_Delay = EroInput::g_Options.m_Debounce = 0;
						for(auto &State : EroInput::g_aState)
							State.ClearPending();
						break;
					case 21: break;
					case 22:
						GameClient()->m_Translate.Disable();
						g_Config.m_TcTranslateAuto = g_Config.m_TcTranslateOutgoing = 0;
						str_copy(g_Config.m_TcTranslateTarget, "en");
						str_copy(g_Config.m_TcTranslateOutgoingTarget, "en");
						break;

					case 53:
						EroSession::Enabled[EroSession::REVIEW] = false;
						EroSession::Enabled[EroSession::SUMMARY] = true;
						EroSession::Enabled[EroSession::QUICK_RETURN] = false;
						EroSession::Enabled[EroSession::RECOVERY] = true;
						EroSession::Enabled[EroSession::PREVIEW] = false;
						EroSession::Interrupt(false);
						EroSession::Tracker = {};
						EroSession::SummaryUntil = 0;
						EroSession::Offer = false;
						EroSession::NextSave = EroSession::Now() + 15000;
						EroSession::Save(Storage());
						break;
					case 32: EroMemory::Values[EroMemory::REGION] = 0; EroLab::Box.m_Enabled = EroLab::Box.m_Alerts = false; break;
					case 64:
						std::fill(EroMemory::Values.begin() + EroMemory::TAB_CLASSIC, EroMemory::Values.begin() + EroMemory::TAB_OPEN, 0);
						break;
					case 81: g_Config.m_SndVolume = g_Config.m_SndGameVolume = 30;
						g_Config.m_EroSpatial = g_Config.m_EroBalance = g_Config.m_EroClean = 0;
						g_Config.m_EroAudioRange = g_Config.m_EroAudioPan = 100;
						g_Config.m_EroUiCategories = 127;
						g_Config.m_SndMusic = 0;
						g_Config.m_SndBackgroundMusicVolume = 15;
						UpdateMusicState();
						break;
					}
				}
			}
		}
		auto Listed = [&](const CQuick &Q) {
			const bool Pinned = EroMemory::Values[EroMemory::PINS + Q.m_Id] != 0;
			if(!s_QuickFilter)
				return Available(Q) && (Manage || Pinned);
			if(((Q.m_Id >= 5 && Q.m_Id <= 9) || Q.m_Id == 12) && !EroBg::PhotoSlot(g_Config.m_EroHomeScene))
				return false;
			if(s_QuickFilter == 1)
				return Pinned;
			return EroMemory::ResetValue(*Q.m_pValue, Q.m_Default, Q.m_Bit) != *Q.m_pValue;
		};
		static int LastFilter = 0;
		if(s_QuickFilter != LastFilter)
			PendingReset = -1;
		LastFilter = s_QuickFilter;
		if(s_QuickFilter || (QuickCount && (Manage || Pins)))
		{
			if(PendingReset >= 0)
			{
				auto Dialog = Line(MainView, 22);
				CUIRect Prompt, Yes, No;
				Dialog.VSplitLeft(Dialog.w * .52f, &Prompt, &Dialog);
				Dialog.VSplitMid(&Yes, &No, 4);
				const char *pName = PendingReset >= 96 ? apGroups[PendingReset - 96] : "";
				for(const auto &Q : s_aQuick)
					if(Q.m_Id == PendingReset)
						pName = Localize(Q.m_pName);
				char aPrompt[160];
				str_format(aPrompt, sizeof(aPrompt), Localize("Reset %s?"), pName);
				Ui()->DoLabel(&Prompt, aPrompt, 11, TEXTALIGN_ML);
				if(Tab(&ConfirmId, Yes, Localize("Confirm"), true))
				{
					for(const auto &Q : s_aQuick)
						if(Listed(Q) && (PendingReset == Q.m_Id || PendingReset == 96 + Q.m_Group))
						{
							*Q.m_pValue = EroMemory::ResetValue(*Q.m_pValue, Q.m_Default, Q.m_Bit);
							if(Q.m_Page == 1)
								EroBg::Save();
						}
					if(s_Section == 1)
						EroBg::Save();
					PendingReset = -1;
				}
				if(Tab(&CancelId, No, Localize("Cancel"), false))
					PendingReset = -1;
			}
			CUIRect Quick;
			MainView.HSplitTop((Manage || s_QuickFilter) ? std::min(145.f, MainView.h * .34f) : std::min(75.f, Pins * 25.f), &Quick, &MainView);
			MainView.HSplitTop(4, nullptr, &MainView);
			EroMemory::CScope QuickScope(64 + MainSection + (Manage ? 12 : 0));
			static CScrollRegion s_aQuickScroll[3];
			auto &QuickScroll = s_aQuickScroll[s_QuickFilter];
			const auto Params = EroBrowserStyle::ScrollStyle();
			QuickScroll.Begin(&Quick, &Params);
			CUIRect List = Quick;
			List.h = 4000;
			int LastGroup = -1;
			if(s_QuickFilter)
				EroBrowserStyle::SettingsHeading(Ui(), TextRender(), Line(List, 22), FontIcon::STAR,
					s_QuickFilter == 1 ? Localize("Favorite settings") : Localize("Changed settings"));
			for(const auto &Q : s_aQuick)
			{
				const int Id = Q.m_Id;
				auto &Pin = EroMemory::Values[EroMemory::PINS + Id];
				if(!Listed(Q))
					continue;
				if((Manage || s_QuickFilter) && LastGroup != Q.m_Group)
				{
					LastGroup = Q.m_Group;
					auto Title = Line(List, 20);
					CUIRect Reset;
					Title.VSplitRight(26, &Title, &Reset);
					EroBrowserStyle::SettingsHeading(Ui(), TextRender(), Title, GroupInfo.m_pIcon, apGroups[LastGroup]);
					if(!s_QuickFilter && ResetIcon(&GroupIds[LastGroup], Reset, Localize("Reset category")))
						PendingReset = 96 + LastGroup;
				}
				auto Row = Line(List, 22);
				if(QuickScroll.RectClipped(Row))
					continue;
				CUIRect Star, Reset, Value;
				Row.VSplitLeft(24, &Star, &Row);
				Row.VSplitRight(26, &Row, &Reset);
				Row.VSplitRight(4, &Row, nullptr);
				TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
				if(Tab(&StarIds[Id], Star, FontIcon::STAR, Pin != 0))
					Pin = !Pin;
				TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
				if(Ui()->MouseHovered(&Star) && g_Config.m_EroSmartHints)
					GameClient()->m_Tooltips.DoToolTip(&StarIds[Id], &Star, Localize(Pin ? "Unpin" : "Pin setting"));
				if(Ui()->MouseHovered(&Row) && g_Config.m_EroSmartHints)
				{
					static char s_aDefault[128];
					str_format(s_aDefault, sizeof(s_aDefault), Localize("Default value: %d"), Q.m_Bit ? int((Q.m_Default & Q.m_Bit) != 0) : Q.m_Default);
					GameClient()->m_Tooltips.DoToolTip(&ValueIds[Id], &Row, s_aDefault);
				}
				if(ResetIcon(&DefaultIds[Id], Reset, Localize("Reset")))
					PendingReset = Id;
				Row.VSplitLeft(5, nullptr, &Row);
				const int Widget = AppearanceWidget(Id);
				if(Widget >= 0)
				{
					CUIRect Edit;
					Row.VSplitRight(std::min(135.f, Row.w * .5f), &Row, &Edit);
					FitLabel(Row, Localize(Q.m_pName), 11, TEXTALIGN_ML);
					ConfigureHud(&ValueIds[Id], Edit, Widget);
					continue;
				}
				int &V = *Q.m_pValue;
				if(Q.m_Bit || Q.m_Max == 1)
				{
					const int Mask = Q.m_Bit ? Q.m_Bit : 1;
					EroBrowserStyle::SwitchRow(Ui(), &ValueIds[Id], Row, Localize(Q.m_pName), (V & Mask) != 0);
					if(Ui()->DoButtonLogic(&ValueIds[Id], 0, &Row, BUTTONFLAG_LEFT))
						V ^= Mask;
				}
				else
				{
					Row.VSplitRight(Row.w * .47f, &Row, &Value);
					Ui()->DoLabel(&Row, Localize(Q.m_pName), 11, TEXTALIGN_ML);
					CUIRect Number;
					Value.VSplitRight(36, &Value, &Number);
					const int Previous = V;
					Rail(Value, &ValueIds[Id], V, Q.m_Min, Q.m_Max);
					if(Previous != V && Q.m_Page == 1)
						EroBg::Save();
					char aValue[24];
					str_format(aValue, sizeof(aValue), "%d", V);
					Ui()->DoLabel(&Number, aValue, 11, TEXTALIGN_MR);
				}
			}
			if(s_QuickFilter && LastGroup == -1)
				FitLabel(Line(List), s_QuickFilter == 1 ? Localize("Use Manage pins and select a star.") : Localize("No changed quick settings."), 11, TEXTALIGN_ML);
			Quick.h = List.y - Quick.y;
			QuickScroll.AddRect(Quick);
			QuickScroll.End();
		}
		auto DrawHud = [&](CUIRect Area, CScrollRegion &Scroll) {
			static CButtonContainer Switches[10];
			static float Hover[10] = {}, Knob[10] = {}, Press[10] = {}, Positions[5] = {};
			static double LastOpen = -1;
			const bool Enter = Now - LastOpen > .28;
			LastOpen = Now;
			float Step = g_Config.m_EroTransitions ? std::min(1.f, Dt / .12f) : 1.f;
			auto Slide = [&](float &V, float Target) {
				V = Enter ? Target : V + std::clamp(Target - V, -Step, Step);
				return V;
			};
			auto Switch = [&](CUIRect &R, int I, const char *Name, int &Setting, int Bit) {
				auto Cell = Line(R, 20);
				bool Hot = Ui()->MouseHovered(&Cell);
				if(Ui()->DoButtonLogic(&Switches[I], 0, &Cell, BUTTONFLAG_LEFT))
				{
					Setting ^= Bit;
					Feedback(I == 0 ? SOUND_CHAT_HIGHLIGHT : SOUND_CHAT_CLIENT);
				}
				bool On = Setting & Bit;
				float H = Slide(Hover[I], Hot ? 1.f : 0.f), K = Slide(Knob[I], On ? 1.f : 0.f), P = Slide(Press[I], Ui()->ActiveItem() == &Switches[I] ? 1.f : 0.f);

				auto Surface = EroThemes::Blend(Card, Highlight, H * .14f + .1f * P + (I == 0 ? .12f * K : .0f));
				EroBrowserStyle::SettingsListRow(Ui(), &Switches[I], Cell);
				Cell.VMargin(7, &Cell);
				CUIRect Track;
				Cell.VSplitRight(34, &Cell, &Track);
				auto Old = TextRender()->GetTextColor();
				TextRender()->TextColor(EroBrowserStyle::SettingsInk(Live.m_Text, Surface));
				Ui()->DoLabel(&Cell, Name, I ? 11.5f : 12.5f, TEXTALIGN_ML);
				TextRender()->TextColor(Old);
				EroBrowserStyle::SettingsSwitch(Track, K);
			};
			auto Slider = [&](CUIRect &R, int Id, const char *Title, int &Value, int Min, int Max, const char *Unit) {
				auto L = Line(R, 14);
				CUIRect Num;
				L.VSplitRight(54, &L, &Num);
				char Buf[32];
				str_format(Buf, sizeof(Buf), "%d%s", Value, Unit);
				Ui()->DoLabel(&L, Title, 11, TEXTALIGN_ML);
				Ui()->DoLabel(&Num, Buf, 11, TEXTALIGN_MR);
				auto Hit = Line(R, 12);
				Hit.VMargin(5, &L);
				bool Hot = Ui()->MouseHovered(&Hit);
				if(Hot)
				{
					Ui()->SetHotItem(&Value);
					if(Ui()->MouseButtonClicked(0))
						Ui()->SetActiveItem(&Value);
				}
				if(Ui()->CheckActiveItem(&Value))
				{
					if(!Ui()->MouseButton(0))
					{
						Ui()->SetActiveItem(nullptr);
						Feedback(SOUND_CHAT_SERVER);
					}
					else
						Value = Min + round_to_int((Max - Min) * std::clamp((Ui()->MouseX() - L.x) / L.w, 0.f, 1.f));
				}
				float K = Slide(Positions[Id], float(Value - Min) / (Max - Min));
				EroBrowserStyle::SettingsRail(L, K, Hot);
			};
			CUIRect Layout = Area, Left, Right;
			bool Stack = Layout.w < 536;
			Layout.w = std::min(Layout.w, 830.f);
			bool Advanced = EroMemory::Flag(5);
			static CButtonContainer AdvancedId;
			const float LeftHeight = !g_Config.m_EroPerfEnabled ? 75.f : Advanced ? 277.f : 164.f;
			const float RightHeight = !g_Config.m_EroPerfEnabled ? 75.f : Advanced ? 300.f : 224.f;
			Layout.h = Stack ? LeftHeight + 10 + RightHeight : std::max(LeftHeight, RightHeight);
			const float Height = Layout.h;
			Scroll.AddRect(Layout);
			if(Stack)
			{
				Layout.HSplitTop(LeftHeight, &Left, &Right);
				Right.HSplitTop(10, nullptr, &Right);
			}
			else
				Layout.VSplitLeft(std::clamp(Layout.w * .41f, 209.f, 315.f), &Left, &Right);
			if(!Stack)
				Right.VSplitLeft(10, nullptr, &Right);
			Left.h = LeftHeight;
			{
				auto Options = Group(Left, Localize("Monitoring HUD"));
				Switch(Options, 0, Localize("Monitoring"), g_Config.m_EroPerfEnabled, 1);
				if(!g_Config.m_EroPerfEnabled)
					return Height;
				Options.HSplitTop(4, nullptr, &Options);
				const char *Labels[] = {"FPS", Localize("Ping"), Localize("Frame time"), Localize("Average frame time"), "1% low FPS", Localize("Spike count"), Localize("Frame time graph")};
				for(int i = 0; i < (Advanced ? 7 : 3); i++)
					Switch(Options, i + 1, Labels[i], g_Config.m_EroPerfMetrics, 1 << i);
				Options.HSplitTop(4, nullptr, &Options);
				auto Hint = Line(Options, 18);
				Ui()->DoLabel(&Hint, Localize("Stats: 60 s   /   Graph: 6 s"), 10, TEXTALIGN_MC);
				auto Sample = Line(Right, 140);
				EroBrowserStyle::SettingsCard(Sample);
				auto PreviewTitle = Line(Sample, 15);
				Ui()->DoLabel(&PreviewTitle, Localize("HUD preview"), 11, TEXTALIGN_MC);
				Sample.Margin(5, &Sample);
				if(!Scroll.RectClipped(Sample))
				{
					if(g_Config.m_EroPerfMetrics)
						EroPerf::Draw(GameClient(), Sample, true);
					else
						Ui()->DoLabel(&Sample, Localize("Select a metric"), 11, TEXTALIGN_MC);
				}
				auto Controls = Right;
				static CButtonContainer EditHud;
				ConfigureHud(&EditHud, Line(Controls, 25), 6);
				if(EroBrowserStyle::Disclosure(Ui(), &AdvancedId, Line(Controls, 21), Localize("Advanced settings"), Advanced))
					Advanced = !Advanced;
				if(Advanced)
					Slider(Controls, 4, Localize("Spike threshold"), g_Config.m_EroPerfThreshold, 1, 250, Localize(" ms"));
			}
			EroMemory::Set(5, Advanced);
			return Height;
		};
		auto ReadShortcut = [&](CUIRect Row, int Index, const char *pLabel, const char *pCommand) {
			static CButtonContainer Read[8], Clear[8];
			static double Error[8]{};
			static CBindSlot Slots[8] = {EMPTY_BIND_SLOT, EMPTY_BIND_SLOT, EMPTY_BIND_SLOT, EMPTY_BIND_SLOT, EMPTY_BIND_SLOT, EMPTY_BIND_SLOT, EMPTY_BIND_SLOT, EMPTY_BIND_SLOT};
			static double Refresh = -1;
			auto &Binds = GameClient()->m_Binds;
			const char *apCommands[] = {"ero_chat_cursor", nullptr, EroTeam::Commands[0], EroTeam::Commands[1], EroTeam::Commands[2], EroTeam::Commands[3], "ero_why_lag", "+ero_camera_lock"};
			if(Now >= Refresh || Now + 1 < Refresh)
			{
				Refresh = Now + .5;
				for(auto &Slot : Slots)
					Slot = EMPTY_BIND_SLOT;
				for(int M = 0; M < KeyModifier::COMBINATION_COUNT; M++)
					for(int K = KEY_FIRST; K < KEY_LAST; K++)
					{
						const char *pBound = Binds.Get(K, M);
						if(!pBound || !*pBound)
							continue;
						for(int i = 0; i < 8; ++i)
							if(apCommands[i] && Slots[i] == EMPTY_BIND_SLOT && !str_comp(pBound, apCommands[i]))
								Slots[i] = CBindSlot(K, M);
					}
			}
			const bool Spec = Index == 1;
			const int Code = g_Config.m_EroSpecKey;
			const auto Old = Spec ? (Code < 0 ? EMPTY_BIND_SLOT : CBindSlot(Code % KEY_LAST, Code / KEY_LAST)) : Slots[Index];
			CUIRect Key;
			Row.VSplitRight(std::min(145.f, Row.w * .48f), &Row, &Key);
			FitLabel(Row, Now < Error[Index] ? Localize("Key already in use") : pLabel, 11, TEXTALIGN_ML);
			auto Result = GameClient()->m_KeyBinder.DoKeyReader(&Read[Index], &Clear[Index], &Key, Old, false);
			auto New = Result.m_Bind;
			if(Result.m_Aborted || New == Old)
				return;
			const int Target = New == EMPTY_BIND_SLOT ? -1 : New.m_Key + KEY_LAST * New.m_ModifierMask;
			if(New != EMPTY_BIND_SLOT)
			{
				const char *Cmd = Binds.Get(New);
				const bool DefaultMouse = Spec && Target == KEY_MOUSE_3 && (!str_comp(Cmd, "toggle_scoreboard_cursor; +spectate") || !str_comp(Cmd, "+spectate"));
				if((*Cmd && !DefaultMouse) || (!Spec && Target == Code))
				{
					Error[Index] = Now + 2;
					return;
				}
			}
			if(Spec)
				g_Config.m_EroSpecKey = Target;
			else
			{
				if(Old != EMPTY_BIND_SLOT && !str_comp(Binds.Get(Old), pCommand))
					Binds.Bind(Old.m_Key, "", false, Old.m_ModifierMask);
				if(New != EMPTY_BIND_SLOT)
					Binds.Bind(New.m_Key, pCommand, false, New.m_ModifierMask);
				Slots[Index] = New;
			}
			Error[Index] = 0;
		};
		bool ShowingLab = false;
		if(Folder == 17)
		{
			MainView.h = 254;
			auto Body = Group(MainView, Localize("Camera"));
			Control(Body, Localize("Velocity Camera"), g_Config.m_EroVelocity, 0, 100);
			Control(Body, Localize("Camera Stabilizer"), g_Config.m_EroStabilizer, 0, 100, "%");
			static CButtonContainer Freeze, Center, Live;
			if(g_Config.m_EroVelocity && Tab(&Freeze, Line(Body), Localize("Freeze Camera"), g_Config.m_EroFreeze))
				g_Config.m_EroFreeze ^= 1;
			if(Tab(&Center, Line(Body), Localize("Smart Recenter"), g_Config.m_EroRecenter))
				g_Config.m_EroRecenter ^= 1;
			ReadShortcut(Line(Body), 7, Localize("Camera Lock (hold)"), "+ero_camera_lock");
			const bool Ready = Client()->State() == IClient::STATE_ONLINE && GameClient()->m_Snap.m_pLocalCharacter && GameClient()->m_Camera.ZoomAllowed();
			if(Tab(&Live, Line(Body), Ready ? Localize("Edit camera in game") : Localize("Join a compatible server to preview"), false) && Ready)
			{
				Ui()->SetActiveItem(nullptr);
				m_CameraEditor = true;
			}
		}
		else if(Folder == 16)
		{
			static CButtonContainer s_Enable;
			MainView.h = 145;
			auto Body = Group(MainView, "Better Spectator");
			if(Tab(&s_Enable, Line(Body), Localize("Search by nickname"), g_Config.m_EroSpectatorPlus))
				g_Config.m_EroSpectatorPlus ^= 1;
			static CButtonContainer Keys;
			if(g_Config.m_EroSpectatorPlus && Tab(&Keys, Line(Body, 25), Localize("Key bindings"), false))
				Navigate(23);
			FitLabel(Line(Body), Localize("Press once to open or close. Use arrows and Enter to select."), 11, TEXTALIGN_ML);
		}
		else if(s_Section == 3)
		{
			auto &Bench = EroLab::Bench;
			auto &Profile = EroLab::Profile;
			enum { MONITORING, DIAGNOSTICS, OPTIMIZATION, INPUT_PAGE, NETWORK_PAGE };
			static int Page = 0, Age = 0;
			static int64_t Selected = -1;
			static CScrollRegion LabScroll;
			const auto Style = EroBrowserStyle::ScrollStyle();
			LabScroll.Begin(&MainView, &Style);
			CUIRect Stream = MainView;
			Stream.h = 12000;
			Stream.w = std::min(Stream.w, 960.f);
			const int ActivePart = MainSection == 1 ? (Subpage == 2 ? NETWORK_PAGE : INPUT_PAGE) :
				Subpage == 1 ? MONITORING : Subpage == 2 ? DIAGNOSTICS : OPTIMIZATION;
			if(ActivePart == MONITORING)
				Stream.y += DrawHud(Stream, LabScroll) + 5;
			else
			{
				CUIRect Content = Stream;
				Content.w = std::min(Content.w, 960.f);
				Content.h = 4000;
				CUIRect Body = Content, Other = Content;
				const bool Split = (Folder == 32 || Folder == 34 || Folder == 11 || Folder == 12 || Folder == 15 || Folder == 33) &&
					EroBrowserStyle::SettingsColumns(Content, Body, Other, 288);
				auto BeginGroup = [&](const char *pLabel) {
					Body.VMargin(7, &Body);
					auto Head = Line(Body, 24);
					EroBrowserStyle::SettingsHeading(Ui(), TextRender(), Head, GroupInfo.m_pIcon, pLabel);
					CUIRect{Head.x, Head.y + Head.h, Head.w, .5f}.Draw(Live.m_Text.WithAlpha(.13f), 0, 0);
				};
				BeginGroup(RouteTitle(Folder));
				auto NextColumn = [&]() {
					if(Split)
					{
						std::swap(Body, Other);
						if(Body.y == Content.y)
							BeginGroup(Folder == 12 ? Localize("Auto Margin · prediction margin") : Folder == 15 ? Localize("Debounce intervals") :
								Folder == 11 ? Localize("Offline Input Tester") : Folder == 33 ? Localize("Preview") :
								Folder == 34 ? Localize("Profiler") : Localize("Details"));
					}
					else
					{
						EroBrowserStyle::Divider(Line(Body, 6));
						if(Folder == 11 || Folder == 12 || Folder == 15)
							EroBrowserStyle::SettingsHeading(Ui(), TextRender(), Line(Body), GroupInfo.m_pIcon,
								Folder == 11 ? Localize("Offline Input Tester") : Folder == 12 ? Localize("Auto Margin · prediction margin") : Localize("Debounce intervals"));
					}
				};
				enum EPart { EVENTS, PROFILER, MEASURE, OPTIMIZE, INPUT_SETTINGS, ANTIPING, NET_STATS };
				auto RenderPart = [&](EPart View) {
					static CButtonContainer aButtonsByPart[7][55];
					auto &Buttons = aButtonsByPart[View];
					auto Action = [&](CUIRect R, int Id, const char *pTitle, bool Active = false) {
						const bool IsSwitch = (View == INPUT_SETTINGS && (Id == 40 || (Id >= 33 && Id <= 36) || Id == 27 || Id == 41 || Id == 45)) || Id == 43 || (View == EVENTS && (Id == 5 || Id == 6));
						if(IsSwitch)
							EroBrowserStyle::SwitchRow(Ui(), &Buttons[Id], R, pTitle, Active);
						else
						{
							const auto Surface = EroBrowserStyle::SettingsSegment(Ui(), &Buttons[Id], R, Active);
							auto Old = TextRender()->GetTextColor();
							TextRender()->TextColor(EroBrowserStyle::SettingsInk(Live.m_Text, Surface));
							FitLabel(R, pTitle, 11.5f, TEXTALIGN_MC);
							TextRender()->TextColor(Old);
						}
						if(!Ui()->DoButtonLogic(&Buttons[Id], 0, &R, BUTTONFLAG_LEFT))
							return false;
						EroExperience::Feedback(Id < 3 ? EroExperience::TAB : EroExperience::CLICK);
						return true;
					};
					auto SmartHint = [&](int Id, const CUIRect &R, const char *pText) {
						if(g_Config.m_EroSmartHints && Ui()->MouseHovered(&R))
							GameClient()->m_Tooltips.DoToolTip(&Buttons[Id], &R, Localize(pText), 270.f);
					};
					auto PassiveHint = [&](int Id, const CUIRect &R, const char *pText) {
						if(g_Config.m_EroSmartHints && Ui()->MouseHovered(&R))
						{
							Ui()->SetHotItem(&Buttons[Id]);
							GameClient()->m_Tooltips.DoToolTip(&Buttons[Id], &R, pText, 270.f);
						}
					};
					auto Expand = [&](int Id, const char *pText) {
						bool Open = EroMemory::Flag(7 + Id);
						static CButtonContainer Ids[8];
						if(EroBrowserStyle::Disclosure(Ui(), &Ids[Id], Line(Body, 21), pText, Open))
							EroMemory::Set(7 + Id, Open = !Open);
						return Open;
					};
					auto Old = TextRender()->GetTextColor();
					TextRender()->TextColor(EroBrowserStyle::SettingsInk(Live.m_Text, Panel));
					auto Label = [&](const char *pText) {
						const float Height = TextRender()->TextBoundingBox(11.f, pText, -1, Body.w).m_H;
						const auto R = Line(Body, std::max(15.f, Height + 2.f));
						Ui()->DoLabel(&R, pText, 11, TEXTALIGN_TL, {.m_MaxWidth = R.w});
					};
					char aBuf[192];
					auto TableRow = [&](int Row, const char **ppValues, int N) {
						auto R = Line(Body, 20);
						EroBrowserStyle::Divider(R);
						const float First = View == NET_STATS ? R.w * .20f : View == PROFILER ? R.w * .26f : R.w * .08f;
						const float Cell = (R.w - First) / (N - 1);
						for(int i = 0; i < N; ++i)
						{
							CUIRect Part;
							R.VSplitLeft(i ? Cell : First, &Part, &R);
							Part.VMargin(2, &Part);
							Ui()->DoLabel(&Part, ppValues[i], Body.w > 550 ? 12.f : 10.f, TEXTALIGN_MC);
						}
					};
					if(View == NET_STATS)
					{
						Label(Localize("Network Monitor"));
						using EroNetwork::CMonitor;
						auto &Monitor = EroNetwork::g_Live;
						const int64_t SampleTime = time_get_nanoseconds().count() / 1000000;
						const bool Online = Client()->State() == IClient::STATE_ONLINE;
						const auto CurrentSettings = EroNetwork::Current();
						const char *apNamesNet[] = {"Classic", "Adaptive", "Responsive"};
						auto Metric = [](char *pOut, int Value) {
							if(Value < 0)
								str_copy(pOut, "—", 16);
							else
								str_format(pOut, 16, "%d", Value);
						};
						char aValues[6][16];
						// Limit freshness to the benchmark window without requesting another reply.
						const bool HasRtt = Online && Monitor.m_RttTime >= 0 && SampleTime >= Monitor.m_RttTime && Monitor.m_Rtt >= 0;
						const auto AgeMs = HasRtt ? SampleTime - Monitor.m_RttTime : 0;
						Metric(aValues[0], HasRtt ? Monitor.m_Rtt : -1);
						Metric(aValues[1], Online && Monitor.m_Change >= 0 && SampleTime >= Monitor.m_Change && SampleTime - Monitor.m_Change < 2500 ? Monitor.m_Jitter : -1);
						Metric(aValues[2], Online ? EroNetwork::g_CurrentMargin : -1);
						Metric(aValues[3], Online ? Client()->ReceiveAgeMs() : -1);
						str_format(aBuf, sizeof(aBuf), Localize("RTT %s · Jitter %s · Prediction Margin %s (ms)"), aValues[0], aValues[1], aValues[2]);
						auto Metrics = Line(Body, 18);
						Ui()->DoLabel(&Metrics, aBuf, 12, TEXTALIGN_ML);
						PassiveHint(46, Metrics, Localize("RTT is round-trip time. Jitter is the last change in server-reported ping. Margin is not input latency."));
						if(HasRtt)
						{
							str_format(aBuf, sizeof(aBuf), Localize(AgeMs > 30000 ? "RTT stale · %d s ago" : "RTT measured %d s ago"), int(AgeMs / 1000));
							Label(aBuf);
						}
						str_format(aBuf, sizeof(aBuf), Localize("Packet age %s ms · 60 s history · — unavailable"), aValues[3]);
						Label(aBuf);
						int aPeaks[12];
						std::fill_n(aPeaks, 12, -1);
						for(const auto &Sample : Monitor.m_aHistory)
						{
							const int64_t Elapsed = SampleTime - Sample.m_Time;
							if(Sample.m_Time < 0 || Elapsed < 0 || Elapsed >= 60000)
								continue;
							const int Bin = 11 - int(Elapsed / 5000);
							aPeaks[Bin] = std::max(aPeaks[Bin], Sample.m_Age);
						}
						auto Graph = Line(Body, 40);
						PassiveHint(45, Graph, Localize("Peak packet age (ms) · last minute, oldest to newest · 5 s per cell"));
						const int MaxPeak = std::max(1, *std::max_element(aPeaks, aPeaks + 12));
						const float BinWidth = Graph.w / 12;
						EroBrowserStyle::Divider(Graph);
						for(int Peak : aPeaks)
						{
							CUIRect Part;
							Graph.VSplitLeft(BinWidth, &Part, &Graph);
							Metric(aValues[0], Peak);
							if(Peak >= 0)
							{
								const float Height = 1 + 24.f * Peak / MaxPeak;
								CUIRect{Part.x + 2, Part.y + 26 - Height, Part.w - 4, Height}.Draw(Highlight.WithAlpha(.62f), 0, 0);
							}
							Part.HSplitTop(26, nullptr, &Part);
							Ui()->DoLabel(&Part, aValues[0], 10, TEXTALIGN_MC);
						}
						Label(Localize(EroNetwork::Advice()));
						const auto &Diagnostics = EroLab::Box;
						const auto EventTime = EroLab::Clock() / 1000000;
						if(Online && Diagnostics.m_Enabled)
						{
							const auto *pRecent = Diagnostics.Event(EventTime, Diagnostics.Preferred(EventTime));
							if(pRecent && EventTime - pRecent->m_Time < Diagnostics.WINDOW)
							{
								str_format(aBuf, sizeof(aBuf), "%s", Localize(Diagnostics.Explain(EventTime)));
								Label(aBuf);
							}
						}
						str_format(aBuf, sizeof(aBuf), Localize("Latency Benchmark · %s (ms)"), Localize(apNamesNet[CurrentSettings.m_Profile]));
						Label(aBuf);
						PassiveHint(44, CUIRect{Body.x, Body.y - 20, Body.w, 20}, Localize("Last 30 s run per profile · ms. Keep the server and settings constant."));
						const char *apColumns[] = {Localize("Profile"), "RTT", Localize("Jitter"), Localize("Avg age"), Localize("Peak age"), Localize("Margin"), "N"};
						TableRow(-1, apColumns, 7);
						for(int Id : {0, 2, 1})
						{
							const auto &Result = EroNetwork::g_aResults[Id];
							const int aNumbers[] = {Result.m_Rtt, Result.m_Jitter, Result.m_Age, Result.m_Peak, Result.m_Margin, Result.m_Count};
							const char *apCells[7] = {Localize(apNamesNet[Id])};
							for(int J = 0; J < 6; ++J)
							{
								Metric(aValues[J], Result.Valid() ? aNumbers[J] : -1);
								apCells[J + 1] = aValues[J];
							}
							TableRow(Id, apCells, 7);
						}
						PassiveHint(43, CUIRect{Body.x, Body.y - 100, Body.w, 100}, Localize("N counts samples. Age is time since receipt. Margin is not input latency."));
						const bool Running = Monitor.m_Status == CMonitor::RUNNING;
						if(Online)
						{
							auto RunRow = Line(Body, 23);
							if(Running)
								str_format(aBuf, sizeof(aBuf), Localize("Cancel · %d s left"), std::max(0, 30 - int((SampleTime - Monitor.m_Start) / 1000)));
							else
								str_copy(aBuf, Localize("Measure current profile · 30 s"));
							if(Action(RunRow, 48, aBuf, Running))
							{
								if(Running)
									Monitor.m_Status = CMonitor::IDLE;
								else
									Monitor.Start(SampleTime, CurrentSettings);
							}
							SmartHint(48, RunRow, "Only replies during the run count. A completed run replaces its profile row.");
						}
						if(Monitor.m_Status == CMonitor::SAVED)
							Label(Localize("Result saved locally."));
						else if(Monitor.m_Status == CMonitor::INTERRUPTED)
							Label(Localize("Run interrupted. Previous results kept."));
						if(Expand(0, Localize("Regional profiles")))
						{
							int &Region = EroMemory::Index(EroMemory::REGION, 3);
							static bool ConfirmRegion = false;
							const char *apRegion[] = {"Europe", "Russia", "Asia", "Custom"};
							auto RegionRow = Line(Body, 23);
							const float RegionWidth = RegionRow.w / 4;
							for(int I = 0; I < 4; ++I)
							{
								CUIRect Part;
								RegionRow.VSplitLeft(RegionWidth, &Part, &RegionRow);
								Part.VMargin(1, &Part);
								if(Action(Part, 49 + I, Localize(apRegion[I]), Region == I))
								{
									Region = I;
									ConfirmRegion = false;
								}
							}
							auto &Slot = EroNetwork::g_aRegions[Region];
							if(Slot.Valid())
							{
								str_format(aBuf, sizeof(aBuf), Localize("%s · Manual %d ms · Auto %s · AntiPing %s · Players %d"),
									Localize(apNamesNet[Slot.m_Profile]), Slot.m_Manual, Localize(Slot.m_Auto ? "On" : "Off"), Localize(Slot.m_Anti ? "On" : "Off"), Slot.m_Players);
								Label(aBuf);
							}
							else
								Label(Localize("Empty slot. Select Save to store your current settings."));
							auto Actions = Line(Body, 23);
							CUIRect FirstButton;
							Actions.VSplitMid(&FirstButton, &Actions, 4);
							const bool Pending = ConfirmRegion && Slot.Valid();
							if(Action(FirstButton, 53, Localize(Pending ? "Cancel" : "Save")))
							{
								if(!Pending)
									Slot = CurrentSettings;
								ConfirmRegion = false;
							}
							if(Slot.Valid() && Action(Actions, 54, Localize(Pending ? "Confirm" : "Apply"), Pending))
							{
								if(Pending)
								{
									Console()->ExecuteLine(Slot.m_Profile == 1 ? "ero_antiping 1" : Slot.m_Profile == 2 ? "ero_antiping 2" : "ero_antiping 0", IConsole::CLIENT_ID_UNSPECIFIED);
									g_Config.m_ClPredictionMargin = Slot.m_Manual;
									EroAntiPing::g_Margin.Enable(Slot.m_Auto != 0);
									g_Config.m_ClAntiPing = Slot.m_Anti;
									g_Config.m_ClAntiPingPlayers = Slot.m_Players;
								}
								ConfirmRegion = !Pending;
							}
							SmartHint(54, Actions, "Review the slot, then confirm. Regions never switch automatically.");
						}
					}
					else if(View == ANTIPING)
					{

						const char *apProfiles[] = {Localize("Classic"), Localize("Responsive"), Localize("Adaptive")};
						const char *apHints[] = {"Classic restores the existing smoothing settings.",
							"Responsive: up to 16 units and 40 ms. Large corrections can look sharper.",
							"Adaptive: up to 20 units and 65 ms. Repeated jitter gets more smoothing."};
						const char *apCommands[] = {"ero_antiping 0", "ero_antiping 2", "ero_antiping 1"};
						const int Current = EroAntiPing::g_Profile == EroAntiPing::RESPONSIVE ? 1 : EroAntiPing::g_Profile == EroAntiPing::ADAPTIVE ? 2 : 0;
						auto Row = Line(Body, 23);
						static bool Choosing = false;
						if(Action(Row, 42, apProfiles[Current], Choosing))
							Choosing = !Choosing;
						CUIRect Arrow;
						Row.VSplitRight(22, nullptr, &Arrow);
						Ui()->DoLabel(&Arrow, Choosing ? "−" : "+", 12, TEXTALIGN_MC);
						SmartHint(42, Row, apHints[Current]);
						if(Choosing)
						{
							for(int I = 0; I < 3; ++I)
							{
								auto Item = Line(Body, 21);
								if(Action(Item, 47 + I, apProfiles[I], Current == I))
								{
									if(Current != I)
										Console()->ExecuteLine(apCommands[I], IConsole::CLIENT_ID_UNSPECIFIED);
									Choosing = false;
								}
								SmartHint(47 + I, Item, apHints[I]);
							}
						}
						const char *apSummary[] = {"Original smoothing", "Shorter visual corrections", "Smoothing follows network stability"};
						auto Summary = Line(Body, 18);
						Ui()->DoLabel(&Summary, Localize(apSummary[Current]), 11, TEXTALIGN_ML);
						PassiveHint(44, Summary, Localize("Smoothing affects other players and their hooks. Repeated jitter gets more smoothing. Recovery ends within 65 ms. Teleports reset it."));
						if(!g_Config.m_ClAntiPing || !g_Config.m_ClAntiPingPlayers)
							Label(Localize("Enable AntiPing and player prediction in DDNet settings."));
						auto &Margin = EroAntiPing::g_Margin;
						NextColumn();
						auto ModeRow = Line(Body, 23);
						if(Action(ModeRow, 43, Margin.m_Enabled ? Localize("Auto Margin 2.1 · Automatic") : Localize("Auto Margin 2.1 · Manual"), Margin.m_Enabled))
							Margin.Enable(!Margin.m_Enabled);
						SmartHint(43, ModeRow, "Automatic adds up to 8 ms. Manual restores the saved value.");
						if(Margin.m_Enabled)
							Label(Localize("Extra margin can add latency."));
						if(!Margin.m_Enabled)
							Control(Body, Localize("Manual margin"), g_Config.m_ClPredictionMargin, 1, 300, Localize(" ms"));
						if(Client()->State() == IClient::STATE_ONLINE)
						{
							str_format(aBuf, sizeof(aBuf), Localize("Manual: %d ms · Engine target: %d ms"),
								g_Config.m_ClPredictionMargin, Margin.Value(g_Config.m_ClPredictionMargin, Margin.m_Supported));
							Label(aBuf);
							if(!Margin.m_Supported)
								Label(Localize("This server fixes the margin at 10 ms."));
						}
					}
					else if(View == INPUT_SETTINGS)
					{
						CUIRect Row;
						const char *apModes[] = {"Classic", "Fast", "Smooth", "Adaptive", "Custom"};
						if(Folder == 11)
						{
						const char *apHelp[] = {
							"Use the original Fast Input offset.",
							"Fast Input offset: 20 ms.",
							"Fast Input offset: 5 ms.",
							"Adaptive: 8–20 ms using prediction time, packet age and available jitter.",
							"Set the Fast Input offset from 0 to 150 ms."};
						Row = Line(Body, 23);
						const float Cell = Row.w / 5;
						for(int I = 0; I < 5; ++I)
						{
							CUIRect Part;
							Row.VSplitLeft(Cell, &Part, &Row);
							Part.VMargin(1, &Part);
							if(Action(Part, 28 + I, Localize(apModes[I]), g_Config.m_EroInputMode == I))
							{
								g_Config.m_EroInputMode = I;
								for(auto &State : EroInput::g_aState)
									State.m_Adaptive = {};
							}
							SmartHint(28 + I, Part, apHelp[I]);
						}
						}
						const int Mode = g_Config.m_EroInputMode;
						const auto &State = EroInput::g_aState[g_Config.m_ClDummy];
						int *apWindows[] = {&g_Config.m_EroInputHook, &g_Config.m_EroInputJump, &g_Config.m_EroInputAttack, &g_Config.m_EroInputMove};
						const char *apLabels[] = {"Hook", "Jump", "Attack", "Movement"};
						auto &Options = EroInput::g_Options;
						const char *pOff = Localize("Off");
						const char *pOn = Localize("On");
						auto Toggle = [&](int Id, const char *pName, int &Value, const char *pHelp) {
							auto ButtonRow = Line(Body, 23);
							if(Action(ButtonRow, Id, pName, Value != 0))
								Value ^= 1;
							SmartHint(Id, ButtonRow, pHelp);
							if(g_Config.m_EroSmartHints && TextRender()->TextWidth(9.5f, Localize(pHelp)) <= Body.w)
							{
								const auto PreviousInk = TextRender()->GetTextColor();
								TextRender()->TextColor(SecondaryInk);
								FitLabel(Line(Body, 15), Localize(pHelp), 10.5f, TEXTALIGN_ML);
								TextRender()->TextColor(PreviousInk);
							}
						};
						if(Folder == 11)
						{
						Toggle(34, Localize("Fast Input · local prediction"), g_Config.m_TcFastInput, "Uses the existing local prediction path. Does not change server timing.");
						if(Mode == EroInput::CUSTOM)
							Control(Body, Localize("Prediction Offset"), Options.m_CustomMs, 0, 150, Localize(" ms"));
						else if(Mode == EroInput::CLASSIC)
							Control(Body, Localize("Prediction Offset"), g_Config.m_TcFastInputAmount, 1, 100, Localize(" ms"));
						else if(Mode == EroInput::ADAPTIVE && Client()->State() == IClient::STATE_OFFLINE && g_Config.m_TcFastInput)
							Label(Localize("Prediction Offset · Adaptive needs a connection"));
						else
						{
							const int Ms = Mode == EroInput::ADAPTIVE ? (g_Config.m_TcFastInput ? State.m_Offset.m_Ms : 0) :
								EroInput::OffsetMs(Mode, g_Config.m_TcFastInput, 0, 0, 0);
							str_format(aBuf, sizeof(aBuf), Localize("%s · %d ms"), Localize("Prediction Offset"), Ms);
							Label(aBuf);
						}
						if(Expand(1, Localize("Advanced settings")))
						{
							Toggle(35, Localize("Others Prediction"), g_Config.m_TcFastInputOthers, "Extend Fast Input to other players. Requires Fast Input and compatible AntiPing settings.");
							str_format(aBuf, sizeof(aBuf), Localize("AntiPing players · mode %d · Original Subtick Aiming %s"), GameClient()->AntiPingPlayers(), g_Config.m_ClSubTickAiming ? pOn : pOff);
							Label(aBuf);
						}
						}
						if(Folder == 13)
							Toggle(36, Localize("Subtick Aiming 2.0 · aim timing"), Options.m_Subtick, "Use the cursor at the last manual hook or attack press for the next input.");
						if(Folder == 15)
						{
							const char *apSnap[] = {"Classic (off)", "Last Input", "Neutral"};
							Row = Line(Body, 23);
							const float WidthPerMode = Row.w / 3;
							for(int I = 0; I < 3; ++I)
							{
								CUIRect Part;
								Row.VSplitLeft(WidthPerMode, &Part, &Row);
								Part.VMargin(1, &Part);
								if(Action(Part, 37 + I, Localize(apSnap[I]), Options.m_Snap == I))
								{
									Options.m_Snap = I;
									for(auto &InputState : EroInput::g_aState)
										InputState.ClearPending();
								}
								SmartHint(37 + I, Part, "Last Input uses the latest held direction. Neutral cancels opposing directions.");
							}
							if(Options.m_Snap == EroInput::LAST_INPUT)
								Control(Body, Localize("Snap Tap delay"), Options.m_Delay, 0, 200, Localize(" ms"));
						}
						if(Folder == 15)
						{
						NextColumn();
						Toggle(40, Localize("Input Debounce"), Options.m_Debounce, "Filter held-key repeats only. A release always permits a new press.");
						if(Options.m_Debounce && Expand(3, Localize("Debounce intervals")))
							for(int I = 0; I < 4; ++I)
								Control(Body, Localize(apLabels[I]), *apWindows[I], 0, 25, Localize(" ms"));
						if(Options.m_Debounce || Options.m_Subtick || Options.m_Snap)
						{
							str_format(aBuf, sizeof(aBuf), Localize("%s · Accepted %u · Filtered %u"), g_Config.m_ClDummy ? Localize("Dummy") : Localize("Player"), State.m_Accepted, State.m_Filtered);
							Label(aBuf);
							if(State.m_AimNs >= 0)
							{
								str_format(aBuf, sizeof(aBuf), Localize("Last %s · cursor %.1f / %.1f · %.1f s ago"), Localize(apLabels[State.m_Aim]), State.m_X, State.m_Y, (time_get_nanoseconds().count() - State.m_AimNs) / 1e9);
								Label(aBuf);
							}
						}
						}
						if(Folder == 14)
						{
						Toggle(45, Localize("Protect timed runs"), EroGores::RunGuard, "Confirm disconnects and team changes during a timed run.");
						const int OldClick = EroGores::ClickEnabled;
						Toggle(41, Localize("Gores 2.2 · left click"), EroGores::ClickEnabled, "Left mouse (+fire): select hammer, strike once, return to gun. No repeats or auto-aim. Main player only. Disabled while copying to Dummy.");
						if(OldClick != EroGores::ClickEnabled)
							EroGores::Click = {};
						if(EroGores::ClickEnabled)
						{
							auto GunRow = Line(Body, 25);
							CUIRect Title;
							GunRow.VSplitLeft(GunRow.w * .32f, &Title, &GunRow);
							FitLabel(Title, Localize("Switch to gun"), 11.5f, TEXTALIGN_ML);
							const char *apClicks[] = {Localize("Off"), Localize("Double click"), Localize("Triple click")};
							const float Step = GunRow.w / 3;
							for(int I = 0; I < 3; I++)
							{
								CUIRect Part;
								GunRow.VSplitLeft(Step, &Part, &GunRow);
								Part.VMargin(1, &Part);
								if(Action(Part, 50 + I, apClicks[I], g_Config.m_EroGoresGun == I))
								{
									g_Config.m_EroGoresGun = I;
									EroGores::Click = {};
								}
							}
							if(g_Config.m_EroGoresGun)
								FitLabel(Line(Body, 18), Localize("Click again to fire. Select the hammer to return."), 11, TEXTALIGN_ML);
						}
						Toggle(27, Localize("Gores · mouse wheel"), g_Config.m_EroGoresMode, "Wheel: hammer / gun · 90 ms guard");
						}
						if(Folder == 11)
						{
							NextColumn();
						Toggle(33, Localize("Smart Tooltips"), g_Config.m_EroSmartHints, "Show explanations when hovering over Input+ controls.");
						if(Client()->State() == IClient::STATE_OFFLINE)
						{
							auto &Test = EroInput::g_Tester;
							Test.m_Visible = true;
							const auto TesterTime = time_get_nanoseconds().count();
							const char *apActions[] = {"Hook", "Jump", "Attack", "Left", "Right"};
							for(int I = 0; I < EroInput::COUNT; ++I)
								if(Test.m_Keys[I] && !Input()->KeyIsPressed(Test.m_Keys[I]))
									Test.m_Keys[I] = 0;
							const int Dir = Test.m_State.Direction(Test.m_Keys[EroInput::LEFT], Test.m_Keys[EroInput::RIGHT], Options, TesterTime);
							str_format(aBuf, sizeof(aBuf), "%s  /  %s", Localize("Offline Input Tester"), Localize(apModes[Mode]));
							Label(aBuf);
							if(Mode == EroInput::ADAPTIVE && g_Config.m_TcFastInput)
								Label(Localize("Prediction Offset · Adaptive needs a connection"));
							else
							{
								str_format(aBuf, sizeof(aBuf), Localize("%s · %d ms"), Localize("Prediction Offset"),
									EroInput::OffsetMs(Mode, g_Config.m_TcFastInput, g_Config.m_TcFastInputAmount, 0, Options.m_CustomMs));
								Label(aBuf);
							}
							PassiveHint(46, CUIRect{Body.x, Body.y - 40, Body.w, 40}, Localize("Try direct binds here. Offset changes prediction only."));
							str_format(aBuf, sizeof(aBuf), "%s %d   %s %d   %s %d   %s %d   %s %d",
								Localize("Hook"), int(Test.m_Keys[0] != 0), Localize("Jump"), int(Test.m_Keys[1] != 0),
								Localize("Attack"), int(Test.m_Keys[2] != 0), Localize("Left"), int(Test.m_Keys[3] != 0), Localize("Right"), int(Test.m_Keys[4] != 0));
							Label(aBuf);
							str_format(aBuf, sizeof(aBuf), "%s · %s", Localize("Movement"), Localize(Dir < 0 ? "Left" : Dir > 0 ? "Right" : "Neutral"));
							Label(aBuf);
							if(Test.m_Last != EroInput::COUNT)
							{
								str_format(aBuf, sizeof(aBuf), "%s · %s · #%u", Localize(apActions[Test.m_Last]), Localize(Test.m_Down ? "Pressed" : "Released"), Test.m_State.m_Accepted);
								Label(aBuf);
								str_format(aBuf, sizeof(aBuf), Localize("Last UI dispatch: %.2f µs. Excludes device and display latency."), Test.m_DispatchNs / 1000.0);
								Label(aBuf);
							}
						}
						}
					}
					else if(View == OPTIMIZE)
					{

						using EroLab::TGraphics;
						static int Choice = EroMemory::Values[EroMemory::OPTIMIZER] ? EroMemory::Index(EroMemory::OPTIMIZER, 4) - 1 : 1;
						static int Pending = 0;
						static TGraphics Reviewed, Proposed;
						if(ResetNow)
						{
							EroMemory::Values[EroMemory::OPTIMIZER] = 0;
							Choice = 1;
							Pending = 0;
						}
						const char *apModes[] = {Localize("Competitive"), Localize("Balanced"), Localize("Quality"), Localize("Low-End")};
						auto Row = Line(Body, 23);
						const float WidthPerMode = Row.w / 4;
						CUIRect Btn;
						for(int i = 0; i < 4; ++i)
						{
							Row.VSplitLeft(WidthPerMode, &Btn, &Row);
							Btn.VMargin(1, &Btn);
							if(Action(Btn, 11 + i, apModes[i], Choice == i))
							{
								Choice = i;
								EroMemory::Values[EroMemory::OPTIMIZER] = i + 1;
								Pending = 0;
							}
						}
						NextColumn();
						auto &Backup = EroLab::Backup;
						int *apFields[] = {&g_Config.m_GfxRefreshRate, &g_Config.m_GfxBackgroundRender, &g_Config.m_EroHomeDetail, &g_Config.m_EroHomeEffects};
						const TGraphics Current{*apFields[0], *apFields[1], *apFields[2], *apFields[3]};
						const bool Offline = Client()->State() == IClient::STATE_OFFLINE && !Bench.m_Active;
						if(!Offline || Current != Reviewed)
							Pending = 0;
						auto Target = Pending == 2 ? Backup.Restore(Current) : EroLab::PROFILES[Choice];
						if(Pending && Proposed != Target)
						{
							Pending = 0;
							Target = EroLab::PROFILES[Choice];
						}
						Label(Pending == 2 ? Localize("Undo preview · manual edits are preserved") : Localize("Current → suggested · preview only"));
						const char *apFieldsText[] = {Localize("Render limit (FPS)"), Localize("Background rendering"), Localize("Menu detail"), Localize("Menu effects")};
						const char *apHints[] = {
							Target[0] ? Localize("Cap GPU work; lower limits can reduce fluidity.") : Localize("0 removes the cap. GPU load may rise."),
							Target[1] ? Localize("Keep rendering when minimized; uses more power.") : Localize("Pause hidden frames to save power."),
							Localize("Interactive menus use more animation."),
							Localize("Lower values draw fewer decorative particles.")};
						for(int i = 0; i < 4; ++i)
						{
							Row = Line(Body, 21);
							EroBrowserStyle::Divider(Row);
							PassiveHint(19 + i, Row, apHints[i]);
							Row.VSplitLeft(Row.w * .45f, &Btn, &Row);
							Ui()->DoLabel(&Btn, apFieldsText[i], 11, TEXTALIGN_ML);
							auto Format = [&](char *pOut, int Value) {
								if(i == 0 && !Value)
									str_copy(pOut, Localize("No limit"), 64);
								else if(i == 1)
									str_copy(pOut, Localize(Value ? "Rendering enabled" : "Rendering disabled"), 64);
								else if(i == 2)
									str_copy(pOut, Localize(Value == 0 ? "Minimal" : Value == 1 ? "Static" : "Interactive"), 64);
								else
									str_format(pOut, 64, i == 0 ? "%d FPS" : "%d%%", Value);
							};
							char aFrom[64], aTo[64];
							Format(aFrom, Current[i]);
							Format(aTo, Target[i]);
							const bool Changed = Current[i] != Target[i];
							str_format(aBuf, sizeof(aBuf), "%s%s%s", aFrom, Changed ? " → " : "", Changed ? aTo : "");
							SLabelProperties Props;
							Props.SetColor(Changed ? Highlight : Theme.m_Text);
							Ui()->DoLabel(&Row, aBuf, 11, TEXTALIGN_MR, Props);
						}
						if(!Offline)
							Label(Localize("Stop testing and disconnect before applying."));
						else
						{
							Row = Line(Body, 23);
							Row.VSplitLeft(Row.w * .5f, &Btn, &Row);
							Btn.VMargin(2, &Btn);
							if(Pending)
							{
								if(Action(Btn, 16, Pending == 2 ? Localize("Confirm undo") : Localize("Confirm changes"), true))
								{
									Backup = Pending == 2 ? EroLab::COptimizerBackup{} : EroLab::COptimizerBackup{Choice, Current};
									for(int i = 0; i < 4; ++i)
										if(Current[i] != Target[i])
											*apFields[i] = Target[i];
									Pending = 0;
								}
								if(Action(Row, 17, Localize("Cancel")))
									Pending = 0;
							}
							else
							{
								if(Current == Target)
									Ui()->DoLabel(&Btn, Localize("Already matches"), 11, TEXTALIGN_MC);
								else if(Action(Btn, 15, Localize("Apply"), true))
									Pending = 1;
								if(Backup.Valid() && Action(Row, 18, Localize("Review undo")))
									Pending = 2;
								Reviewed = Current;
								Proposed = Pending == 2 ? Backup.Restore(Current) : Target;
							}
							Label(Localize("One backup. Applying replaces the previous undo point."));
						}
						if(Bench.m_Done)
						{
							const auto &Last = Bench.m_aResults[Bench.m_Done - 1];
							str_format(aBuf, sizeof(aBuf), Localize("UI 01    %.1f FPS    P99 %.2f ms"), Last.m_Fps, Last.m_P99);
							Label(aBuf);
						}
						auto &Box = EroLab::Box;
						if(Box.m_Enabled)
							Label(Localize(Box.Advice(Box.Recent(EroLab::Clock() / 1000000, 30))));
					}
					else if(View == EVENTS)
					{
						auto &B = EroLab::Box;
						const auto Stamp = EroLab::Clock() / 1000000;
						auto Btn = Line(Body, 23);
						if(Action(Btn, 5, "BlackBox", B.m_Enabled))
						{
							B.Reset();
							Selected = -1;
							B.m_Enabled = !B.m_Enabled;
						}
						SmartHint(5, Btn, "Off by default. Local memory only. Example: bind F8 ero_why_lag");
						if(!B.m_Enabled)
						{
							TextRender()->TextColor(Old);
							return;
						}
						Btn = Line(Body, 23);
						if(Action(Btn, 6, Localize("Alerts"), B.m_Alerts))
							B.m_Alerts = !B.m_Alerts;
						auto Row = Line(Body, 23);
						if(Action(Row, 7, Localize("Why did I lag?"), true))
						{
							Selected = -1;
							B.Notify(Stamp, B.Explain(Stamp));
						}
						if(B.m_Enabled)
						{
							char aLivePing[32] = "N/A";
							if(B.HasPing(Stamp))
								str_format(aLivePing, sizeof(aLivePing), Localize("%d ms"), B.m_Previous);
							if(B.m_Current > 0 && Stamp - B.m_LastFrame < 1000)
							{
								str_format(aBuf, sizeof(aBuf), Localize("Now · %.0f FPS · %.1f ms/frame · Ping %s"), 1000. / B.m_Current, B.m_Current, aLivePing);
								Label(aBuf);
							}
							SmartHint(7, Row, "Only changed ping values count. Old samples expire.");
							Label(Localize("30 s analysis · 120 s history · Packet loss unavailable"));
							if(const auto *pLast = B.Event(Stamp, B.Preferred(Stamp)); !pLast || Stamp - pLast->m_Time >= B.WINDOW)
								Label(Localize(B.Explain(Stamp)));
							if(!B.Event(Stamp, Selected))
								Selected = -1;
							auto Id = Selected < 0 ? (B.Event(Stamp, B.Preferred(Stamp)) ? B.Preferred(Stamp) : -1) : Selected;
							if(Id >= 0)
							{
								Row = Line(Body, 23);
								const float Third = Row.w / 3;
								Row.VSplitLeft(Third, &Btn, &Row);
								if(Action(Btn, 19, Localize("Older event")))
								{
									const auto Older = B.Find(Stamp, Id - 1);
									if(Older >= 0)
										Selected = Older;
								}
								Row.VSplitLeft(Third, &Btn, &Row);
								if(Action(Btn, 20, Localize("Latest event"), Selected < 0))
									Selected = -1;
								if(Action(Row, 21, Localize("Newer event")))
									Selected = B.Find(Stamp, Id + 1, 1);
								if(Selected >= 0)
									Id = Selected;
								if(Split)
									NextColumn();
								const auto &S = *B.Event(Stamp, Id);
								char aPing[64] = "N/A", aStability[64] = "N/A";
								if(S.m_Ping >= 0)
									str_format(aPing, sizeof(aPing), Localize("%d / %d / %+d ms"), S.m_Ping, S.m_Base, S.m_Ping - S.m_Base);
								if(S.m_Jitter >= 0 && S.m_Change < 0)
									str_format(aStability, sizeof(aStability), Localize("N/A / %d ms"), S.m_Jitter);
								else if(S.m_Jitter >= 0)
									str_format(aStability, sizeof(aStability), Localize("%d / %d ms"), S.m_Change, S.m_Jitter);
								using BoxType = EroLab::CBlackBox;
								auto Kind = [](int Flags) {
									switch(Flags)
									{
									case BoxType::FRAME: return Localize("Local frame");
									case BoxType::NETWORK: return Localize("Network");
									case BoxType::FRAME | BoxType::NETWORK: return Localize("Mixed");
									case BoxType::FOCUS: return Localize("Window focus");
									case BoxType::CONNECT: return Localize("Connecting");
									case BoxType::LOAD: return Localize("Map loading");
									default: return Localize("Uncertain");
									}
								};
								auto Heading = [&](const char *pTitle) {
									auto TitleBar = Line(Body, 20);
									EroBrowserStyle::Divider(TitleBar);
									TitleBar.VMargin(5, &TitleBar);
									TextRender()->TextColor(Theme.m_Text);
									Ui()->DoLabel(&TitleBar, pTitle, 12, TEXTALIGN_ML);
									TextRender()->TextColor(EroBrowserStyle::SettingsInk(Live.m_Text, Panel));
								};
								const int Flags = S.m_Flags;
								const bool Context = Flags == B.FOCUS || Flags == B.CONNECT || Flags == B.LOAD;
								const bool Strong = Flags == B.FRAME && S.m_Count >= 5 && S.m_Spikes > 1 && S.m_Jitter < 10;
								const char *pLevel = Context ? Localize("Observed transition") :
									Strong ? Localize("High confidence") :
									Flags == B.UNKNOWN || S.m_ReceiveAge >= 0 || S.m_Count < (Flags == 3 ? 10 : 5) ? Localize("Low confidence") : Localize("Medium confidence");
								str_format(aBuf, sizeof(aBuf), "%s · %s", Selected < 0 ? Localize("Latest event") : Localize("Selected event"), Kind(Flags));
								Heading(aBuf);
								Label(pLevel);
								Heading(Localize("Likely cause"));
								Label(Localize(Context ? B.Reason(Flags) : B.Diagnosis(S)));
								if(Context)
									Label(Localize("Loading or switching windows can pause drawing."));
								Heading(Localize("What to try"));
								if(Context)
									Label(Localize("Check again in play before changing settings."));
								else
								{
									Label(Localize(B.Advice(Flags)));
									if(S.m_Spikes && g_Config.m_GfxRefreshRate && 1000.f / g_Config.m_GfxRefreshRate >= S.m_Threshold)
										Label(Localize("Set the threshold above that time to avoid false alerts."));
									if(Flags & B.NETWORK)
										Label(Localize("After the run compare ping on nearby servers."));
								}
								if(Expand(4, Localize("Technical measurements")))
								{
									if(S.m_Drop)
										Label(Localize("FPS fell across several frames."));
									if(S.m_ReceiveAge >= 0)
									{
										str_format(aBuf, sizeof(aBuf), Localize("Time since last receive · %d ms"), S.m_ReceiveAge);
										Label(aBuf);
									}
									if(S.m_Spikes && S.m_Normal > 0)
									{
										str_format(aBuf, sizeof(aBuf), Localize("Frame time · usual %.2f ms · peak %.2f ms"), S.m_Normal, S.m_Peak);
										Label(aBuf);
									}
									str_format(aBuf, sizeof(aBuf), Localize("%s: %.1f s    %s: %.2f ms    %s: %d / %d"), Localize("Age"), (Stamp - S.m_Time) / 1000., Localize("Peak"), S.m_Peak, Localize("Spikes / frames"), S.m_Spikes, S.m_Frames);
									Label(aBuf);
									str_format(aBuf, sizeof(aBuf), "%s: %s", Localize("Ping / baseline / deviation"), aPing);
									Label(aBuf);
									str_format(aBuf, sizeof(aBuf), "%s: %s", Localize("Absolute step / smoothed variation"), aStability);
									Label(aBuf);
									PassiveHint(46, CUIRect{Body.x, Body.y - 40, Body.w, 40}, Localize("Baseline is your usual ping. Variation tracks changes."));
								}
								Row = Line(Body, 23);
								Row.w = std::min(Row.w, 210.f);
								if(Action(Row, 22, Localize("Copy technical report")))
								{
									char aReport[768], aThreshold[24] = "N/A";
									if(S.m_Threshold)
										str_format(aThreshold, sizeof(aThreshold), "%d", S.m_Threshold);
									str_format(aReport, sizeof(aReport), "BlackBox 120s | %s | normal_ms=%.2f fps_drop=%d receive_age_ms=%d loss=N/A age_ms=%lld peak_ms=%.2f frames=%d spikes=%d threshold_ms=%s ping/base/delta=%s step/variation=%s samples=%d",
										B.Diagnosis(S), S.m_Normal, int(S.m_Drop), S.m_ReceiveAge, (long long)(Stamp - S.m_Time), S.m_Peak, S.m_Frames, S.m_Spikes, aThreshold, aPing, aStability, S.m_Count);
									Input()->SetClipboardText(aReport);
									B.Notify(Stamp, "Technical report copied.");
								}
								if(Split)
									NextColumn();
								Heading(Localize("120 s history · age / peak / type"));
								auto Index = Id;
								for(int i = 0; i < 4 && Index >= 0; ++i)
								{
									const auto &Entry = *B.Event(Stamp, Index);
									auto History = Line(Body, 16);
									EroBrowserStyle::Divider(History);
									if(Ui()->DoButtonLogic(&Buttons[23 + i], Index == Id, &History, BUTTONFLAG_LEFT))
										Selected = Index;
									CUIRect Time, Peak;
									History.VSplitLeft(History.w * .25f, &Time, &History);
									History.VSplitLeft(History.w * .38f, &Peak, &History);
									SLabelProperties Props;
									Props.SetColor(Index == Id ? Highlight : Theme.m_Text);
									str_format(aBuf, sizeof(aBuf), Localize("%.1f s"), (Stamp - Entry.m_Time) / 1000.);
									Ui()->DoLabel(&Time, aBuf, 11, TEXTALIGN_ML, Props);
									str_format(aBuf, sizeof(aBuf), Localize("%.1f ms"), Entry.m_Peak);
									Ui()->DoLabel(&Peak, aBuf, 11, TEXTALIGN_ML, Props);
									Ui()->DoLabel(&History, Kind(Entry.m_Flags), 11, TEXTALIGN_ML, Props);
									Index = B.Find(Stamp, Index - 1);
								}
							}
						}
					}
					else if(View == MEASURE)
					{
						Label(Localize("Benchmark"));
						auto Row = Line(Body, 23);
						CUIRect Btn;
						Row.VSplitLeft(145, &Btn, &Row);
						if(Client()->State() == IClient::STATE_OFFLINE && !Profile.m_Active)
						{
							if(Action(Btn, 9, Localize("Run benchmark"), true))
								Bench.Start(Graphics()->ScreenWidth(), Graphics()->ScreenHeight(), g_Config.m_EroPerfThreshold);
						}
						else
							{
							Btn.Draw(Card, IGraphics::CORNER_ALL, 5);
							Ui()->DoLabel(&Btn, Localize("Run benchmark"), 11, TEXTALIGN_MC);
							Ui()->DoLabel(&Row, Client()->State() != IClient::STATE_OFFLINE ? Localize("Disconnect first") : Localize("Stop profiler first"), 11, TEXTALIGN_MC);
						}
						if(Profile.m_Active || Client()->State() != IClient::STATE_OFFLINE)
						{ /* Show the block reason only. */ }
						else if(Bench.m_Aborted)
							Ui()->DoLabel(&Row, Localize("Test interrupted"), 11, TEXTALIGN_MC);
						else if(Bench.m_Done)
						{
							str_format(aBuf, sizeof(aBuf), Localize("%d × %d   /   > %d ms"), Bench.m_Width, Bench.m_Height, Bench.m_Threshold);
							Ui()->DoLabel(&Row, aBuf, 11, TEXTALIGN_MC);
						}
						const char *apHeader[] = {"#", "FPS", "1% low", "0.1% low", Localize("P95 ms"), Localize("P99 ms"), Localize("Spikes"), Localize("Frames")};
						TableRow(-1, apHeader, 8);
						for(int i = 0; i < Bench.m_Done; ++i)
						{
							const auto &R = Bench.m_aResults[i];
							char aCells[8][24];
							const char *apCells[8];
							const double aFields[] = {double(i + 1), R.m_Fps, R.m_Low, R.m_Tail, R.m_P95, R.m_P99, double(R.m_Spikes), double(R.m_Count)};
							for(int j = 0; j < 8; ++j)
							{
								str_format(aCells[j], sizeof(aCells[j]), j == 0 || j >= 6 ? "%.0f" : "%.2f", aFields[j]);
								apCells[j] = aCells[j];
							}
							TableRow(i, apCells, 8);
						}
						if(Expand(5, Localize("About the test")))
						{
							Label(Localize("Offline UI test. Three passes, each with 2 s warm-up and 8 s sampling."));
							Label(Localize("Keep the window focused. Compare identical settings and resolution."));
							Label(Localize("Low FPS uses mean duration of the slowest frames. Short samples are noisy."));
							Label(Localize("UI workload only. VRAM and GPU time unavailable."));
							Label(Localize("Check UI performance in Benchmark. Game FPS may differ."));
						}
						if(Expand(6, Localize("PC specifications")))
						{
							static const int Cores = SDL_GetCPUCount();
							static const int Ram = SDL_GetSystemRAM();
							char aCpu[24] = "N/A", aRam[24] = "N/A";
							if(Cores > 0)
								str_format(aCpu, sizeof(aCpu), "%d", Cores);
							if(Ram > 0)
								str_format(aRam, sizeof(aRam), "%.1f GiB", Ram / 1024.);
							int Major, Minor, Patch;
							const char *pApi = nullptr;
							if(!Graphics()->GetDriverVersion(GRAPHICS_DRIVER_AGE_TYPE_DEFAULT, Major, Minor, Patch, pApi, BACKEND_TYPE_AUTO) || !pApi)
								pApi = "N/A";
							const char *pGpu = Graphics()->GetRendererString();
							str_format(aBuf, sizeof(aBuf), "%s: %s    RAM: %s    %s    %d × %d", Localize("CPU threads"), aCpu, aRam, pApi, Graphics()->ScreenWidth(), Graphics()->ScreenHeight());
							Label(aBuf);
							str_format(aBuf, sizeof(aBuf), "GPU: %s", pGpu && *pGpu ? pGpu : "N/A");
							Label(aBuf);
						}
					}
					else
					{
						auto Row = Line(Body, 23);
						CUIRect Btn;
						Row.VSplitLeft(110, &Btn, &Row);
						SmartHint(4, Btn, "U / R = Update / Render. Mean time per call and peak of either callback.");
						if(Action(Btn, 4, Profile.m_Active ? Localize("Stop capture") : Localize("Start capture"), Profile.m_Active))
						{
							Profile.Set(!Profile.m_Active);
							Page = Age = 0;
						}
						if(Profile.m_Active)
							Age = 0;
						if(Profile.m_Size)
						{
							const auto &Snap = Profile.Get(Age);
							const int Pages = (Profile.m_Count + 6) / 7;
							const double Seconds = Snap.m_Elapsed / 1e9;
							auto Arrow = [&](int Id, const char *pLabel) {
								Row.VSplitLeft(29, &Btn, &Row);
								Btn.VMargin(2, &Btn);
								return Action(Btn, Id, pLabel);
							};
							if(!Profile.m_Active)
							{
								if(Arrow(5, "−"))
									Age = std::min(Age + 1, Profile.m_Size - 1);
								if(Arrow(6, "+"))
									Age = std::max(0, Age - 1);
							}
							str_format(aBuf, sizeof(aBuf), "%d / %d    ·    %.1f FPS    ·    %d / %d", Profile.m_Size - Age, Profile.m_Size, Snap.m_Frames / Seconds, Page + 1, Pages);
							Row.VSplitRight(58, &Btn, &Row);
							Ui()->DoLabel(&Row, aBuf, 10.5f, TEXTALIGN_MC);
							Row = Btn;
							if(Arrow(7, "<"))
								Page = (Page + Pages - 1) % Pages;
							if(Arrow(8, ">"))
								Page = (Page + 1) % Pages;
							const char *apHeader[] = {Localize("Component"), Localize("U µs"), Localize("R µs"), Localize("Peak µs"), Localize("U/s"), Localize("R/s"), "%"};
							TableRow(-1, apHeader, 7);
							PassiveHint(10, CUIRect{Body.x, Body.y - 25, Body.w, 25}, Localize("U/s and R/s are calls per second. Share includes waits."));
							for(int i = Page * 7; i < std::min(Page * 7 + 7, Profile.m_Count); ++i)
							{
								int Id = Snap.m_Order[i];
								const auto &R = Snap.m_Rows[Id];
								char aCells[6][24];
								const char *apCells[7] = {Localize(Profile.m_apNames[Id])};
								const double aFields[] = {R.m_Update.MeanUs(), R.m_Render.MeanUs(), std::max(R.m_Update.m_Peak, R.m_Render.m_Peak) / 1000., R.m_Update.m_Calls / Seconds, R.m_Render.m_Calls / Seconds, R.Cost() * 100. / Snap.m_Elapsed};
								for(int j = 0; j < 6; ++j)
								{
									str_format(aCells[j], sizeof(aCells[j]), j == 3 || j == 4 ? "%.0f" : "%.2f", aFields[j]);
									apCells[j + 1] = aCells[j];
								}
								TableRow(i, apCells, 7);
							}
						}
						Label(Localize("Stop to review up to eight 1 s windows. Capture adds overhead."));
					}
					TextRender()->TextColor(Old);
				};
				switch(ActivePart)
				{
				case DIAGNOSTICS:
				{
					static CButtonContainer Details;
					if(EroBrowserStyle::Disclosure(Ui(), &Details, Line(Body, 23), Localize("Network Monitor"), s_NetworkDetails))
						s_NetworkDetails = !s_NetworkDetails;
					if(s_NetworkDetails)
						RenderPart(NET_STATS);
					RenderPart(EVENTS);
				}
					break;
				case OPTIMIZATION:
					if(Folder == 34)
					{
						RenderPart(MEASURE);
						NextColumn();
						RenderPart(PROFILER);
					}
					else
						RenderPart(OPTIMIZE);
					break;
				case INPUT_PAGE:
					RenderPart(INPUT_SETTINGS);
					break;
				case NETWORK_PAGE:
					RenderPart(ANTIPING);
					break;
				}
				Content.h = std::max(Body.y, Other.y) - Content.y + 6;
				for(const auto &Column : {Body, Other})
					if(Column.y > Content.y)
						CUIRect{Column.x - 6, Content.y, Column.w + 12, Column.y - Content.y + 2}.DrawOutline(Live.m_Text.WithAlpha(.15f));
				LabScroll.AddRect(Content);
				Stream.y += Content.h + 6;
			}
			LabScroll.AddRect(CUIRect{MainView.x, MainView.y, MainView.w, Stream.y - MainView.y});
			LabScroll.End();
			ShowingLab = true;
		}
		if(ShowingLab || Folder == 17 || Folder == 16)
		{
			// Keep the shared restart warning below the page.
		}
		else if(ActiveGroup == 8)
		{
			auto VisualSwitch = [&](CUIRect &R, int Index, const char *pLabel, int &Value) {
				static EroMotion::CTrack s_aTracks[6];
				auto Row = Line(R);
				auto *pTrack = &s_aTracks[Index];
				if(Ui()->DoButtonLogic(pTrack, 0, &Row, BUTTONFLAG_LEFT))
					Value ^= 1;
				EroBrowserStyle::SettingsListRow(Ui(), pTrack, Row);
				CUIRect Switch;
				Row.VSplitRight(34, &Row, &Switch);
				FitLabel(Row, pLabel, 11, TEXTALIGN_ML);
				EroBrowserStyle::SettingsSwitch(Switch, pTrack->Update(EroMotion::Now(), float(Value), g_Config.m_EroTransitions ? 0.12f : 0.f));
			};
			static CScrollRegion s_aScroll[4];
			auto &Scroll = s_aScroll[Folder - 43];
			const auto Style = EroBrowserStyle::ScrollStyle();
			Scroll.Begin(&MainView, &Style);
			CUIRect Left, Right;
			const bool Wide = EroBrowserStyle::SettingsColumns(MainView, Left, Right);
			static int s_aReset[10];
			constexpr float aHeights[] = {160, 216, 236, 160, 250, 124, 88, 88, 250, 284};
			float Height = 0;
			const int aEntityCards[] = {8, 2, 3};
			for(int CardIndex = 0; CardIndex < (Folder == 44 || Folder == 45 ? 3 : 2); ++CardIndex)
			{
				const int Index = Folder == 45 && CardIndex == 2 ? 9 : Folder == 44 ? aEntityCards[CardIndex] : 2 * (Folder - 43) + CardIndex;
				CUIRect CardRect = Wide ? (CardIndex ? Right : Left) : MainView;
				if(!Wide)
					CardRect.y += Height;
				else if(CardIndex == 2)
					CardRect.y += aHeights[Folder == 45 ? 5 : 2] + 6;
				CardRect.h = aHeights[Index];
				Height = std::max(Height, CardRect.y - MainView.y + CardRect.h + 6);
				CUIRect Reset = CardRect;
				Reset.Margin(6, &Reset);
				Reset.h = 20;
				switch(Index)
				{
				case 0:
				{
					auto R = Group(CardRect, Localize("Map colors"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroWorldLight = 100;
						g_Config.m_EroWorldContrast = 100;
						g_Config.m_EroWorldSat = 100;
					}
					Control(R, Localize("Brightness"), g_Config.m_EroWorldLight, 50, 150, "%");
					Control(R, Localize("Contrast"), g_Config.m_EroWorldContrast, 50, 150, "%");
					Control(R, Localize("Map saturation"), g_Config.m_EroWorldSat, 0, 200, "%");
					break;
				}
				case 1:
				{
					auto R = Group(CardRect, Localize("Map layers"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroBackdrop = 100;
						g_Config.m_EroDesignAlpha = 100;
						g_Config.m_EroSoftBg = 0;
						g_Config.m_EroSampling = 0;
					}
					Control(R, Localize("Decorative background"), g_Config.m_EroBackdrop, 0, 100, "%");
					Control(R, Localize("Visual layers"), g_Config.m_EroDesignAlpha, 0, 100, "%");
					Control(R, Localize("Soft background"), g_Config.m_EroSoftBg, 0, 4, "");
					static CButtonContainer s_aChoices[3];
					const char *apOptions[] = {Localize("Original"), Localize("Pixel"), Localize("Smooth")};
					FitLabel(Line(R, 14), Localize("Texture sampling"), 11, TEXTALIGN_ML);
					Choices(R, s_aChoices, apOptions, 3, g_Config.m_EroSampling, 3);
					break;
				}
				case 8:
				{
					auto R = Group(CardRect, Localize("Entity textures"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroEntityLight = 100;
						g_Config.m_EroEntityContrast = 100;
						g_Config.m_EroEntitySat = 100;
						g_Config.m_EroEntitySampling = 0;
						g_Config.m_EroEntityBlur = 0;
					}
					Control(R, Localize("Brightness"), g_Config.m_EroEntityLight, 50, 150, "%");
					Control(R, Localize("Contrast"), g_Config.m_EroEntityContrast, 50, 150, "%");
					Control(R, Localize("Saturation"), g_Config.m_EroEntitySat, 0, 200, "%");
					static CButtonContainer s_aSampling[3];
					const char *apSampling[] = {Localize("Original"), Localize("Pixel"), Localize("Smooth")};
					FitLabel(Line(R, 14), Localize("Texture sampling"), 11, TEXTALIGN_ML);
					Choices(R, s_aSampling, apSampling, 3, g_Config.m_EroEntitySampling, 3);
					Control(R, Localize("Entity background blur"), g_Config.m_EroEntityBlur, 0, 4);
					break;
				}
				case 2:
				{
					auto R = Group(CardRect, Localize("Tile opacity"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroIceAlpha = 100;
						g_Config.m_EroHookAlpha = 100;
						g_Config.m_EroNoHookAlpha = 100;
						g_Config.m_EroTeleAlpha = 100;
						g_Config.m_EroOtherAlpha = 100;
					}
					Control(R, Localize("Freeze"), g_Config.m_EroIceAlpha, 0, 100, "%");
					Control(R, Localize("Hookable"), g_Config.m_EroHookAlpha, 0, 100, "%");
					Control(R, Localize("Unhookable"), g_Config.m_EroNoHookAlpha, 0, 100, "%");
					Control(R, Localize("Teleport"), g_Config.m_EroTeleAlpha, 0, 100, "%");
					Control(R, Localize("Other tiles"), g_Config.m_EroOtherAlpha, 0, 100, "%");
					break;
				}
				case 3:
				{
					auto R = Group(CardRect, Localize("Tile patterns"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroPattern = 0;
						g_Config.m_EroScaleBorder = 0;
					}
					static CButtonContainer s_aChoices[4];
					const char *apOptions[] = {Localize("Original"), Localize("Stripes"), Localize("Dots"), Localize("Solid fill")};
					FitLabel(Line(R, 14), Localize("Block pattern"), 11, TEXTALIGN_ML);
					Choices(R, s_aChoices, apOptions, 4, g_Config.m_EroPattern, 2);
					VisualSwitch(R, 0, Localize("Adaptive outline"), g_Config.m_EroScaleBorder);
					break;
				}
				case 4:
				{
					auto R = Group(CardRect, Localize("Player visibility"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroSelfBorder = 0;
						g_Config.m_EroSmartNames = 0;
						g_Config.m_EroSmoothWeapon = g_Config.m_EroSmoothRotation = 0;
						g_Config.m_EroWeaponPower = 60;
						g_Config.m_EroRotationPower = 50;
					}
					VisualSwitch(R, 1, Localize("Contrast outline"), g_Config.m_EroSelfBorder);
					VisualSwitch(R, 2, Localize("Smart nameplates"), g_Config.m_EroSmartNames);
					VisualSwitch(R, 4, Localize("Smooth weapon switch"), g_Config.m_EroSmoothWeapon);
					if(g_Config.m_EroSmoothWeapon)
						Control(R, Localize("Switch intensity"), g_Config.m_EroWeaponPower, 0, 100, "%");
					VisualSwitch(R, 5, Localize("Smooth rotation"), g_Config.m_EroSmoothRotation);
					if(g_Config.m_EroSmoothRotation)
						Control(R, Localize("Hammer and ninja swing"), g_Config.m_EroRotationPower, 0, 100, "%");
					break;
				}
				case 5:
				{
					auto R = Group(CardRect, Localize("Color separation"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroTeeSat = 100;
						g_Config.m_EroWeaponSat = 100;
					}
					Control(R, Localize("Tee saturation"), g_Config.m_EroTeeSat, 0, 200, "%");
					Control(R, Localize("Weapon saturation"), g_Config.m_EroWeaponSat, 0, 200, "%");
					break;
				}
				case 9:
				{
					auto R = Group(CardRect, Localize("Freeze effects"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroIce = 0;
						g_Config.m_EroIcePower = 65;
						g_Config.m_EroIceHue = 198;
						g_Config.m_EroIceFxAlpha = 75;
					}
					static CButtonContainer s_aIce[4];
					const char *apModes[] = {Localize("Standard"), Localize("Frost"), Localize("Crystals"), Localize("Ice glow")};
					Choices(R, s_aIce, apModes, 4, g_Config.m_EroIce, 2);
					if(g_Config.m_EroIce)
					{
						Control(R, Localize("Hue"), g_Config.m_EroIceHue, 0, 360, "°");
						Control(R, Localize("Intensity"), g_Config.m_EroIcePower, 0, 100, "%");
						Control(R, Localize("Opacity"), g_Config.m_EroIceFxAlpha, 0, 100, "%");
					}
					CTeeRenderInfo Info;
					Info.Apply(GameClient()->m_Skins.CreditPreview("default"));
					Info.m_Size = 56;
					const auto Pos = R.Center();
					RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, EMOTE_NORMAL, vec2(1,0), Pos);
					DrawEroFreeze(Graphics(), Pos, Info.m_Size, 1.f);
					break;
				}
				case 6:
				{
					auto R = Group(CardRect, Localize("Particles"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroDustSat = 100;
					}
					Control(R, Localize("Particle saturation"), g_Config.m_EroDustSat, 0, 200, "%");
					break;
				}
				case 7:
				{
					auto R = Group(CardRect, Localize("Particle density"));
					if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
					{
						g_Config.m_EroCrowdDust = 0;
					}
					VisualSwitch(R, 3, Localize("Reduce decoration in crowds"), g_Config.m_EroCrowdDust);
					break;
				}
				}
			}
			Scroll.AddRect(CUIRect{MainView.x, MainView.y, MainView.w, Height});
			Scroll.End();
		}
		else if(s_Section >= 6)
		{
			const int Original = s_Section;
			if(Folder == 111)
			{
				static CButtonContainer Topics[7];
				auto Row = Line(MainView, 22);
				for(int i = 0; i < 7; ++i)
				{
					if(i == 4)
						Row = Line(MainView, 22);
					CUIRect Cell;
					Row.VSplitLeft(MainView.w / 4, &Cell, &Row);
					Cell.VMargin(2, &Cell);
					const int Topic = i ? 112 + i : 0;
					if(Tab(&Topics[i], Cell, i ? Localize(apFolders[11][i + 1]) : Localize("Overview"), s_GuideTopic == Topic))
						s_GuideTopic = Topic;
				}
			}
			const int Renderer = s_Section;
			EroExperience::Draw(GameClient(), MainView, s_Section, Folder == 111 && s_GuideTopic ? s_GuideTopic : Folder, ResetNow, GroupInfo.m_pIcon, RouteTitle(Folder));
			if(s_Section != Renderer && s_Section != 12)
			{
				SavedSection = s_Section;
				SavedFolder = s_Section == 8 ? 82 : s_Section == 5 ? 53 : 0;
			}
			else if(s_Section == Renderer)
				s_Section = Original;
			if(s_Section == 12)
			{
				s_Section = 11;
				g_Config.m_UiToolboxPage = 2;
				EroFriends::Reveal = true;
				SetMenuPage(PAGE_INTERNET);
				if(Client()->State() == IClient::STATE_ONLINE)
					m_GamePage = PAGE_NETWORK;
			}
		}
		else if(s_Section == 0 && Subpage == 6)
		{
			static CScrollRegion s_FontScroll;
			static CButtonContainer s_aPrevious[EroType::COUNT], s_aNext[EroType::COUNT], s_Snap, s_Tint;
			static int s_aReset[4];
			const auto Style = EroBrowserStyle::ScrollStyle();
			s_FontScroll.Begin(&MainView, &Style);
			CUIRect Left, Right;
			const bool Wide = EroBrowserStyle::SettingsColumns(MainView, Left, Right);
			const char *apTitles[] = {Localize("Fonts"), Localize("Numeric indicators"), Localize("Text spacing"), Localize("Text shadow")};
			const char *apRoles[] = {Localize("Interface"), Localize("Chat"), Localize("Name plates"), "HUD", "FPS", Localize("Ping"), Localize("Speed"), Localize("Timer")};
			const char *apSamples[] = {"Меню · Play", "Привет! Hello!", "Игрок_Tee", "Раунд 2", "240 FPS", "32 ms", "18.42", "01:24.36"};
			const auto &Faces = *TextRender()->GetCustomFaces();
			auto FaceName = [&](int Index) -> const char * {
				if(Index == 0)
					return "";
				if(Index == 1)
					return "Source Han Sans";
				if(Index == 2)
					return "Glow Sans J Compressed Book";
				return Faces[Index - 3].c_str();
			};
			float Height = 0;
			for(int Index = 0; Index < 4; ++Index)
			{
				CUIRect Box = Wide ? (Index % 2 ? Right : Left) : MainView;
				Box.y += Wide ? (Index >= 2 ? 242.f : 0.f) : Height;
				Box.h = Index < 2 ? 236.f : Index == 2 ? 194.f : 232.f;
				Height = std::max(Height, Box.y - MainView.y + Box.h + 6);
				auto R = Group(Box, apTitles[Index]);
				CUIRect Reset = Box;
				Reset.Margin(6, &Reset);
				Reset.h = 20;
				if(ResetIcon(&s_aReset[Index], Reset, Localize("Reset group")))
				{
					if(Index < 2)
						for(int i = 4 * Index; i < 4 * Index + 4; ++i)
							EroType::Face(i)[0] = 0;
					else if(Index == 2)
						g_Config.m_EroTracking = g_Config.m_EroLeading = g_Config.m_EroFontSnap = 0;
					else
					{
						g_Config.m_EroShadowColor = g_Config.m_EroShadowAlpha = 0;
						g_Config.m_EroShadowX = g_Config.m_EroShadowY = 1;
						g_Config.m_EroShadowSoft = 40;
					}
				}
				if(Index < 2)
				{
					for(int i = 4 * Index; i < 4 * Index + 4; ++i)
					{
						CUIRect Row = Line(R, 21), Label, Prev, Next;
						Row.VSplitLeft(Row.w * .32f, &Label, &Row);
						FitLabel(Label, apRoles[i], 11, TEXTALIGN_ML);
						Row.VSplitLeft(22, &Prev, &Row);
						Row.VSplitRight(22, &Row, &Next);
						char *pName = EroType::Face(i);
						const int Delta = int(Tab(&s_aNext[i], Next, "›", false)) - int(Tab(&s_aPrevious[i], Prev, "‹", false));
						if(Delta)
						{
							const int Count = int(Faces.size()) + 3;
							int Selected = 0;
							for(int j = 1; j < Count; ++j)
								if(str_comp(FaceName(j), pName) == 0)
									Selected = j;
							str_copy(pName, FaceName((Selected + Delta + Count) % Count), sizeof(g_Config.m_EroFontUi));
						}
						FitLabel(Row, *pName ? pName : Index ? Localize("Use HUD font") : Localize("Default"), 11, TEXTALIGN_MC);
						const EroType::CScope Preview(static_cast<EroType::ERole>(i));
						FitLabel(Line(R, 17), apSamples[i], 12, TEXTALIGN_MC);
					}
				}
				else if(Index == 2)
				{
					Control(R, Localize("Letter spacing"), g_Config.m_EroTracking, 0, 12, "%");
					Control(R, Localize("Line spacing"), g_Config.m_EroLeading, 0, 30, "%");
					if(Tab(&s_Snap, Line(R), Localize("Round font size to nearest pixel"), g_Config.m_EroFontSnap))
						g_Config.m_EroFontSnap ^= 1;
					FitLabel(Line(R, 40), "Аа Бб · EroClient\n1234567890", 12, TEXTALIGN_MC);
				}
				else
				{
					DoLine_ColorPicker(&s_Tint, 22, 11, 4, &R, Localize("Shadow color"), &g_Config.m_EroShadowColor, ColorRGBA(0, 0, 0, 1), false, nullptr, false);
					Control(R, Localize("Opacity"), g_Config.m_EroShadowAlpha, 0, 100, "%");
					Control(R, Localize("Horizontal offset"), g_Config.m_EroShadowX, -4, 4, " px");
					Control(R, Localize("Vertical offset"), g_Config.m_EroShadowY, -4, 4, " px");
					Control(R, Localize("Softness"), g_Config.m_EroShadowSoft, 0, 100, "%");
				}
			}
			s_FontScroll.AddRect(CUIRect{MainView.x, MainView.y, MainView.w, Height});
			s_FontScroll.End();
		}
		else if(s_Section == 0 && Subpage == 5)
		{
			static CButtonContainer Filters[4], Quiet, Flash;
			MainView.h = std::min(MainView.h, 250.f);
			auto R = Group(MainView, Localize("Accessibility"));
			const char *Modes[] = {Localize("Off"), Localize("Grayscale"), Localize("Warm"), Localize("Cool")};
			Choices(R, Filters, Modes, 4, g_Config.m_EroFilter, 2);
			Control(R, Localize("UI contrast"), g_Config.m_EroContrast, 0, 100, "%");
			if(Tab(&Flash, Line(R), Localize("Reduce flashes"), g_Config.m_EroReduceFlash))
				g_Config.m_EroReduceFlash ^= 1;
			if(Tab(&Quiet, Line(R), Localize("Reduce decoration"), g_Config.m_EroQuiet))
				g_Config.m_EroQuiet ^= 1;
			auto Info = Line(R);
			FitLabel(Info, Localize("Filters affect UI colors only. Reduced flashes disable pulses and fades."), 11, TEXTALIGN_ML);
		}
		else if(s_Section == 0)
		{
			static CScrollRegion s_ContentScroll;
			const auto Clip = MainView;
			const auto StyleParams = EroBrowserStyle::ScrollStyle();
			s_ContentScroll.Begin(&MainView, &StyleParams);
			CUIRect Stream = MainView;
			Stream.h = 8000;
			for(int s_Subsection = 0; s_Subsection < 3; ++s_Subsection)
			{
				if(s_Subsection != (Subpage == 1 ? 0 : Subpage - 2))
					continue;
				CUIRect Content = Stream;
				const bool Stack = Content.w < 536;
				const float GalleryWidth = Stack ? Content.w : Content.w - 10 - std::clamp(Content.w * .28f, 206.f, 265.f);
				const int Cols = std::clamp(int((GalleryWidth - 14) / 108), 1, 5);
				const float TileHeight = std::clamp((GalleryWidth - 14) / Cols * .59f, 65.f, 81.f);
				bool s_Favs = EroMemory::Flag(20);
				int Visible = 0;
				if(!s_Subsection)
					for(int i = 0; i < EroThemes::ThemeCount; i++)
						if((!s_Favs || (g_Config.m_EroStars & (1 << i))) && EroThemes::Get(i).m_pName)
							Visible++;
				float GalleryHeight = 44 + TileHeight * std::max(1, (Visible + Cols - 1) / Cols);
				Content.h = s_Subsection == 0 ? (Stack ? GalleryHeight + 350 : std::max(340.f, GalleryHeight)) : s_Subsection == 1 ? (Stack ? 474 : 250) :
																		     (Stack ? 625 : 336);
				s_ContentScroll.AddRect(Content);
				Stream.y += Content.h + 8;
				CUIRect Style = Content, Appearance{};
				if(!s_Subsection)
				{
					if(Stack)
					{
						Content.HSplitTop(GalleryHeight, &Style, &Appearance);
						Appearance.HSplitTop(10, nullptr, &Appearance);
					}
					else
					{
						Content.VSplitLeft(GalleryWidth, &Style, &Appearance);
						Appearance.VSplitLeft(10, nullptr, &Appearance);
						Appearance.y = std::clamp(Clip.y, Content.y, Content.y + Content.h - 340);
						Appearance.h = 340;
					}
					TextRender()->TextColor(EroBrowserStyle::SettingsInk(Live.m_Text, Panel));
				}
				CUIRect Left = Content, Right;
				if(s_Subsection != 0)
				{
					Left.w = std::min(Left.w, 760.f);
					if(Stack)
						Left.HSplitTop(s_Subsection == 1 ? 250 : 336, &Left, &Right);
					else
						Left.VSplitMid(&Left, &Right, 10);
					if(Stack)
						Right.HSplitTop(10, nullptr, &Right);
				}
				if(s_Subsection == 1)
				{
					int &Id = g_Config.m_TcWindowFormat;
					const char *Labels[] = {Localize("Custom"), "4:3", "3:4", "16:9", "21:9", "32:9", Localize("Native")};
					static CButtonContainer Ids[7];
					Left.h = Id ? 146 : 234;
					auto R = Group(Left, Localize("Game image stretch"));
					Choices(R, Ids, Labels, 7, Id, 3);
					if(!Id)
					{
						Control(R, Localize("Ratio width"), g_Config.m_TcWindowCustomWidth, 640, 7680);
						Control(R, Localize("Ratio height"), g_Config.m_TcWindowCustomHeight, 480, 4320);
					}
					Right.h = 210;
					R = Group(Right, Labels[Id]);
					float Native = Graphics()->ScreenAspect();
					float Ratios[] = {float(g_Config.m_TcWindowCustomWidth) / g_Config.m_TcWindowCustomHeight, 4.f / 3, 3.f / 4, 16.f / 9, 21.f / 9, 32.f / 9, Native};
					float Ratio = Ratios[Id];
					auto Frame = Line(R, 127);
					auto Fit = [](CUIRect Area, float Aspect) {float W=std::min(Area.w,Area.h*Aspect);return CUIRect{Area.Center().x-W/2,Area.Center().y-W/Aspect/2,W,W/Aspect}; };
					auto Outer = Fit(Frame, Native);
					Outer.Draw(Live.m_Text.WithAlpha(.55f), 0, 0);
					Outer.Margin(1, &Outer);
					Outer.Draw(Back, 0, 0);
					auto Inside = Fit(Outer, Ratio);
					Inside.Draw(Highlight, 0, 0);
					Inside.Margin(1, &Inside);
					Inside.Draw(Panel, 0, 0);
					for(int i = 1; i < 6; i++)
					{
						CUIRect{Inside.x + i * Inside.w / 6, Inside.y, .6f, Inside.h}.Draw(Live.m_Text.WithAlpha(.12f), 0, 0);
						CUIRect{Inside.x, Inside.y + i * Inside.h / 6, Inside.w, .6f}.Draw(Live.m_Text.WithAlpha(.12f), 0, 0);
					}
					char Caption[96];
					str_format(Caption, sizeof(Caption), "%s  ×%.2f", Localize("Horizontal scale"), Native / Ratio);
					auto L = Line(R);
					Ui()->DoLabel(&L, Caption, 12, TEXTALIGN_MC);
				}
				if(s_Subsection == 0)
				{
					using namespace EroThemes;

					static int s_Edit = -1;
					static unsigned s_Colors[4], s_Initial[4];
					static ColorRGBA s_Original[4];
					static CLineInputBuffered<49, 12> s_Name;
					static CButtonContainer s_B[12], s_Stars[ThemeCount], s_Choices[ThemeCount], s_Reset[5];
					static float s_Hover[ThemeCount] = {};
					int Id = g_Config.m_TcMenuTheme;
					auto Target = EroThemes::Selected();
					static int s_Preview = -1, s_LastId = -1;
					if(Id != s_LastId || s_Edit >= 0)
						s_Preview = -1;
					s_LastId = Id;
					auto PreviewTile = [&](CUIRect R, const Palette &P) {
						R.Draw(P.m_Back, IGraphics::CORNER_ALL, 4);
						R.Margin(4, &R);
						CUIRect Side, Header, Column;
						R.VSplitLeft(R.w * .23f, &Side, &R);
						Side.Draw(P.m_Panel, IGraphics::CORNER_ALL, 2);
						Side.Margin(2, &Side);
						Side.HSplitTop(4, &Header, &Side);
						Header.Draw(P.m_Accent, IGraphics::CORNER_ALL, 1);
						R.VSplitLeft(4, nullptr, &R);
						R.HSplitTop(5, &Header, &R);
						Header.Draw(P.m_Text.WithAlpha(.23f), IGraphics::CORNER_ALL, 2);
						R.HSplitTop(3, nullptr, &R);
						R.VSplitMid(&Column, &R, 3);
						Column.Draw(P.m_Panel, IGraphics::CORNER_ALL, 2);
						R.Draw(P.m_Panel, IGraphics::CORNER_ALL, 2);
						R.Margin(3, &R);
						R.HSplitTop(2, &Header, &R);
						Header.Draw(P.m_Accent, IGraphics::CORNER_ALL, 1);
					};
					EroBrowserStyle::SettingsCard(Style);
					Style.Margin(7, &Style);
					CUIRect Row;
					Style.HSplitTop(25, &Row, &Style);
					Row.VSplitMid(&Button, &Row, 4);
					if(Tab(&s_B[0], Button, Localize("All"), !s_Favs))
						s_Favs = false;
					if(Tab(&s_B[1], Row, Localize("Favorites"), s_Favs))
						s_Favs = true;
					Style.HSplitTop(5, nullptr, &Style);
					const float W = Style.w / Cols;
					int N = 0;
					for(int i = 0; i < EroThemes::ThemeCount; i++)
					{
						auto P = i == Id ? Target : Get(i);
						bool Star = g_Config.m_EroStars & (1 << i);
						if(!P.m_pName || (s_Favs && !Star))
							continue;
						if(N++ % Cols == 0)
							Style.HSplitTop(TileHeight, &Row, &Style);
						Row.VSplitLeft(W, &Button, &Row);
						Button.Margin(2, &Button);
						if(s_ContentScroll.RectClipped(Button))
							continue;
						bool Hot = Ui()->MouseHovered(&Button);
						float &H = s_Hover[i];
						H = g_Config.m_EroTransitions ? std::clamp(H + (Hot ? 1 : -1) * Dt / (g_Config.m_EroTransitions == 1 ? .12f : .15f), 0.f, 1.f) : float(Hot);
						Button.Draw(i == Id ? P.m_Accent : Blend(Card, P.m_Text, .07f + H * .22f), IGraphics::CORNER_ALL, 6);
						CUIRect Inner, Label, Icon;
						Button.Margin(i == Id ? 1.7f : 1, &Inner);
						EroBrowserStyle::SettingsCard(Inner);
						Inner.Margin(4, &Inner);
						Inner.HSplitTop(18, &Label, &Inner);
						Label.VSplitRight(18, &Label, &Icon);
						PreviewTile(Inner, P);
						TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
						TextRender()->TextColor(Star ? Highlight : Live.m_Text.WithAlpha(.46f));
						Ui()->DoLabel(&Icon, FontIcon::STAR, 11, TEXTALIGN_MC);
						TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
						TextRender()->TextColor(EroBrowserStyle::SettingsInk(Live.m_Text, Card));
						FitLabel(Label, i >= 15 && i < 23 ? P.m_pName : Localize(P.m_pName), 11, TEXTALIGN_ML);
						if(Ui()->DoButtonLogic(&s_Stars[i], 0, &Icon, BUTTONFLAG_LEFT))
							g_Config.m_EroStars ^= 1 << i;
						if(!Ui()->MouseHovered(&Icon) && Ui()->DoButtonLogic(&s_Choices[i], 0, &Button, BUTTONFLAG_LEFT))
						{
							Select(i);
							s_Edit = -1;
						}
					}
					if(!N)
					{
						Style.HSplitTop(40, &Row, nullptr);
						Ui()->DoLabel(&Row, Localize("No favorites yet"), 11, TEXTALIGN_MC);
					}
					Style = Appearance;
					EroBrowserStyle::SettingsCard(Style);
					Style.Margin(10, &Style);
					Style.HSplitTop(24, &Row, &Style);
					if(s_Edit >= 0)
						Ui()->DoEditBox(&s_Name, &Row, 12, IGraphics::CORNER_ALL, {}, &Card);
					else
					{
						const int DisplayId = s_Preview >= 0 ? s_Preview : Id;
						const char *pName = s_Preview >= 0 ? Get(s_Preview).m_pName : Target.m_pName;
						FitLabel(Row, DisplayId >= 15 && DisplayId < 23 ? pName : Localize(pName), 16, TEXTALIGN_ML);
					}
					Style.HSplitTop(5, nullptr, &Style);

					auto Draft = [&](int i) { return s_Colors[i] == s_Initial[i] ? s_Original[i] : color_cast<ColorRGBA>(ColorHSLA(s_Colors[i])); };
					Palette DraftTheme = s_Preview < 0 ? Target : Get(s_Preview);
					if(s_Edit >= 0)
						DraftTheme = {s_Name.GetString(), Draft(0), Draft(1), Draft(2), Draft(3)};
					EroThemes::PreviewVisible = s_Preview >= 0 || s_Edit >= 0;
					if(EroThemes::PreviewVisible)
						EroThemes::Preview = DraftTheme;
					Style.HSplitTop(7, nullptr, &Style);
					if(s_Edit >= 0)
					{
						const char *apLabels[] = {Localize("Background"), Localize("Panels"), Localize("Accent hue"), Localize("Text")};
						ColorRGBA aDefaults[] = {Target.m_Back, Target.m_Panel, Target.m_Accent, Target.m_Text};
						for(int i = 0; i < 4; i++)
							DoLine_ColorPicker(&s_Reset[i], 22, 11, 4, &Style, apLabels[i], &s_Colors[i], aDefaults[i], false, nullptr, false);
						Style.HSplitTop(26, &Row, &Style);
						Row.VSplitMid(&Button, &Row, 5);
						if(Tab(&s_B[2], Button, Localize("Cancel"), false))
							s_Edit = -1;
						else if(s_Name.GetString()[0] && Tab(&s_B[3], Row, Localize("Save"), true))
						{
							str_format(Slot(s_Edit), sizeof(g_Config.m_EroPalette0), "%06x%06x%06x%06x:%s", Draft(0).Pack(false), Draft(1).Pack(false), Draft(2).Pack(false), Draft(3).Pack(false), s_Name.GetString());
							Select(s_Edit);
							s_Edit = -1;
							s_Favs = false;
						}
					}
					else
					{
						// Preview is independent of the saved theme.
						static CButtonContainer s_Swatches[4];
						constexpr int Presets[] = {11, 23, 24, 25};
						Style.HSplitTop(22, &Row, &Style);
						const float Width = Row.w / 4;
						for(int i = 0; i < 4; ++i)
						{
							Row.VSplitLeft(Width, &Button, &Row);
							Button.Margin(2, &Button);
							const auto P = Get(Presets[i]);
							if(s_Preview == Presets[i])
								Button.Draw(P.m_Text, IGraphics::CORNER_ALL, 4);
							CUIRect Chip;
							Button.Margin(2, &Chip);
							Chip.Draw(P.m_Accent, IGraphics::CORNER_ALL, 3);
							GameClient()->m_Tooltips.DoToolTip(&s_Swatches[i], &Button, Localize(P.m_pName));
							if(Ui()->DoButtonLogic(&s_Swatches[i], 0, &Button, BUTTONFLAG_LEFT))
								s_Preview = Presets[i];
						}
						Style.HSplitTop(26, &Row, &Style);
						if(s_Preview >= 0)
						{
							Row.VSplitMid(&Button, &Row, 4);
							if(Tab(&s_B[10], Button, Localize("Apply"), false))
							{
								Select(s_Preview);
								s_Preview = -1;
							}
							if(Tab(&s_B[11], Row, Localize("Cancel"), false))
								s_Preview = -1;
						}
						else
							Ui()->DoLabel(&Row, Localize("Color palette"), 11, TEXTALIGN_MC);
						DoLine_ColorPicker(&s_Reset[4], 22, 11, 4, &Style, Localize("Accent hue"), &g_Config.m_UiColor, Id < 7 ? ColorRGBA(.48f, .62f, .87f, .89f) : Get(Id).m_Accent.WithAlpha(.89f), false, nullptr, true);
						Control(Style, Localize("Panel opacity"), g_Config.m_EroPanelOpacity, 25, 100, "%");
						Control(Style, Localize("Corner radius"), g_Config.m_EroPanelRadius, 0, 18, " px");
						Style.HSplitTop(25, &Row, &Style);
						if(Tab(&s_B[4], Row, Localize("Random theme"), false))
						{
							int aIds[ThemeCount], Count = 0;
							for(int i = 0; i < EroThemes::ThemeCount; i++)
								if(i != Id && Get(i).m_pName)
									aIds[Count++] = i;
							Select(aIds[std::rand() % Count]);
						}
						Style.HSplitTop(5, nullptr, &Style);
						Style.HSplitTop(25, &Row, &Style);
						int Free = 15;
						while(Free < 23 && Get(Free).m_pName)
							Free++;
						auto Edit = [&](int SlotId) {
							s_Edit = SlotId;
							s_Name.Set(SlotId == Id ? Target.m_pName : Localize("My theme"));
							int n = 0;
							for(auto C : {Target.m_Back, Target.m_Panel, Target.m_Accent, Target.m_Text})
							{
								s_Original[n] = C;
								s_Initial[n] = s_Colors[n] = color_cast<ColorHSLA>(C).Pack(false);
								++n;
							}
						};
						if(Free < 23)
						{
							if(Tab(&s_B[5], Row, Localize("Create copy"), true))
								Edit(Free);
						}
						else
							Ui()->DoLabel(&Row, Localize("Theme limit reached"), 11, TEXTALIGN_MC);
						if(Id >= 15 && Id < 23)
						{
							Style.HSplitTop(5, nullptr, &Style);
							Style.HSplitTop(25, &Row, &Style);
							Row.VSplitMid(&Button, &Row, 5);
							if(Tab(&s_B[6], Button, Localize("Edit"), false))
								Edit(Id);
							if(Tab(&s_B[7], Row, Localize("Delete"), false))
							{
								*Slot(Id) = 0;
								g_Config.m_EroStars &= ~(1 << Id);
								Select(0);
							}
						}
					}
				}
				TextRender()->TextColor(TextRender()->DefaultTextColor());
				if(s_Subsection == 2)
				{
					CUIRect CursorPanel;
					Left.HSplitTop(185, &Left, &CursorPanel);
					CursorPanel.HSplitTop(6, nullptr, &CursorPanel);
					auto Cursor = Group(CursorPanel, Localize("Ero Cursor"));
					static CButtonContainer Styles[3], ResetTint;
					const char *apStyles[] = {Localize("Default"), Localize("Ring"), Localize("Diamond")};
					Choices(Cursor, Styles, apStyles, 3, g_Config.m_EroCursor, 3);
					Control(Cursor, Localize("Ingame cursor scale"), g_Config.m_TcCursorScale, 0, 500, "%");
					if(g_Config.m_EroCursor)
						DoLine_ColorPicker(&ResetTint, 22, 11, 4, &Cursor, Localize("Cursor tint"), &g_Config.m_EroCursorColor, ColorRGBA(1, 1, 1, 1), false, nullptr, false);
					auto R = Group(Left, Localize("Layout"));
					Control(R, Localize("Panel width"), g_Config.m_EroHomeWidth, 300, 540);
					Control(R, Localize("Position"), g_Config.m_EroHomePosition, 0, 100, "%");
					static CButtonContainer Reset, Detail[3], Animation[4];
					auto L = Line(R);
					L.w = std::min(185.f, L.w);
					if(ResetIcon(&Reset, L, Localize("Reset menu layout")))
					{
						g_Config.m_EroHomeWidth = 380;
						g_Config.m_EroHomePosition = 50;
					}
					if(Client()->State() == IClient::STATE_OFFLINE)
					{
						static CButtonContainer s_Tutorial, s_Home;
						if(Tab(&s_Home, Line(R, 22), Localize("Customize main menu"), false))
						{
							m_MenusStart.EditHome(g_Config.m_EroHomeButtons);
							SetShowStart(true);
						}
						auto Tutorial = Line(R, 21);
						if(Tab(&s_Tutorial, Tutorial, Localize("Tutorial"), false))
							JoinTutorial();
					}
					const char *D[] = {Localize("Minimal"), Localize("Static"), Localize("Interactive")};
					const char *A[] = {Localize("Off"), Localize("Minimal"), Localize("Standard"), Localize("Expressive")};
					for(int i = 0; i < 2; i++)
					{
						auto Box = Line(Right, i ? 180 : 90);
						R = Group(Box, i ? "Ero Motion 2.0" : Localize("Home detail"));
						if(i)
						{
							constexpr int aModes[] = {0, 3, 1, 2};
							int Choice = 0;
							while(aModes[Choice] != g_Config.m_EroTransitions && Choice < 3)
								++Choice;
							Choices(R, Animation, A, 4, Choice, 2);
							g_Config.m_EroTransitions = aModes[Choice];
							Control(R, Localize("Motion speed"), g_Config.m_EroMotionSpeed, 50, 200, "%");
							static CButtonContainer Fade;
							if(Tab(&Fade, Line(R), Localize("Map transitions"), g_Config.m_EroMapFade))
								g_Config.m_EroMapFade ^= 1;
						}
						else
						{
							Choices(R, Detail, D, 3, g_Config.m_EroHomeDetail, 3);
							L = Line(R, 16);
							Ui()->DoLabel(&L, Localize("Scene and cursor response"), 10, TEXTALIGN_ML);
						}
					}
				}
				EroMemory::Set(20, s_Favs);
			}
			s_ContentScroll.AddRect(CUIRect{MainView.x, MainView.y, MainView.w, Stream.y - MainView.y});
			s_ContentScroll.End();
		}
		else if(s_Section == 1)
		{
			static CScrollRegion Scroll;
			static CButtonContainer FilterIds[1], Tiles[26], Stars[26], Modes[7], Cycle[4], PreviewId, Collapse, Fit[3], ImportId, DeleteId, ResetId;
			int &Filter = EroMemory::Index(EroMemory::BACKGROUNDS, 2);
			static bool Failed = false;
			static CLineInputBuffered<1024> Path;
			if(EroBg::ImportResult)
			{
				Failed = EroBg::ImportResult < 0;
				EroBg::ImportResult = 0;
				if(!Failed)
				{
					Path.Set("");
					Filter = 2;
					Scroll.Reset();
				}
			}
			const char *Filters[] = {Localize("Built-in"), Localize("Favorites"), Localize("My backgrounds")};
			int Count = 0, Free = -1, Ids[19];
			for(int I = 0; I < 19; I++)
			{
				if(!EroBg::Available(I))
				{
					if(EroBg::PhotoSlot(I) && Free < 0)
						Free = I - 15;
					continue;
				}
				if((Filter == 0 && !EroBg::BuiltIn(I)) || (Filter == 1 && !(g_Config.m_EroBgFavorites & (1 << I))) || (Filter == 2 && I != 5 && !EroBg::PhotoSlot(I)))
					continue;
				Ids[Count++] = I;
			}
			CUIRect HeaderRow = Line(MainView), Import;
			HeaderRow.VSplitRight(120, &HeaderRow, &Import);
			HeaderRow.VSplitRight(8, &HeaderRow, nullptr);
			if(Free >= 0)
			{
				if(Tab(&ImportId, Import, Localize("Import PNG"), true))
				{
					if(Client()->State() != IClient::STATE_OFFLINE && !Path.GetString()[0])
					{
						Filter = 2;
						Scroll.Reset();
					}
					else
					{
						str_copy(EroBg::PendingPath, Path.GetString());
						EroBg::PendingSlot = Free;
						EroBg::Pending = EroBg::ETask::IMPORT;
					}
				}
			}
			else
				Ui()->DoLabel(&Import, "4 / 4 PNG", 12, TEXTALIGN_MC);
			CUIRect FilterBar = HeaderRow;
			FilterBar.w = std::min(450.f, FilterBar.w);
			int Before = Filter;
			if(Tab(&FilterIds[0], FilterBar, Filters[Filter], false))
				Filter = (Filter + 1) % 3;
			if(g_Config.m_EroSmartHints && Ui()->MouseHovered(&FilterBar))
				GameClient()->m_Tooltips.DoToolTip(&FilterIds[0], &FilterBar, Localize("Cycle built-in, favorite and imported backgrounds."));
			if(Filter != Before)
			{
				Path.Set("");
				Scroll.Reset();
				Failed = false;
			}
			MainView.HSplitTop(8, nullptr, &MainView);
			if(Filter == 2 || Failed)
			{
				auto Box = Line(MainView, 21);
				Path.SetEmptyText(Localize("PNG path or use Import PNG"));
				Ui()->DoEditBox(&Path, &Box, 11, IGraphics::CORNER_ALL, {}, &Card);
				if(Failed)
				{
					auto Error = Line(MainView, 16);
					Ui()->DoLabel(&Error, Localize("Invalid PNG or size above 12 MiB / 4 MP"), 11, TEXTALIGN_ML);
				}
			}
			bool ResetAfterDraw = false;
			bool Folded = EroMemory::Flag(21);
			CUIRect Left = MainView, Right{};
			auto Params = EroBrowserStyle::ScrollStyle();
			Params.m_ScrollUnit = 48;
			EroMemory::CScope::Select(Filter ? EroMemory::FOLDER_PAGE + 4 + Filter : EroMemory::FOLDER_PAGE + Folder);
			Scroll.Begin(&Left, &Params);
			const float Width = std::min(Left.w, 840.f);
			Left.w = Width;
			const int Columns = std::clamp(int(Width / 125), 1, 4);
			const float Height = std::min(140.f, (Width / Columns - 14) * .5625f + 33);
			const float GalleryH = Count ? ((Count + Columns - 1) / Columns) * Height : 30;
			int Current = EroBg::Available(g_Config.m_EroHomeScene) ? g_Config.m_EroHomeScene : 0;
			const bool Custom = EroBg::PhotoSlot(Current);
			const bool Split = Custom && Width >= 565;
			const bool WideEffects = !Split && Width >= 540;
			const float SettingsH = WideEffects ? (Folded ? 134.f : 282.f) : (Folded ? 168.f : 366.f);
			Left.h = GalleryH + 12 + SettingsH + (Custom && !Split ? 370 : 0) + (Split && Folded ? 200 : 0);
			Scroll.AddRect(Left);
			Left.HSplitTop(GalleryH, &Left, &Right);
			Right.HSplitTop(12, nullptr, &Right);
			CUIRect Row;
			for(int n = 0; n < Count; n++)
			{
				int I = Ids[n];

				if(n % Columns == 0)
					Left.HSplitTop(Height, &Row, &Left);
				Row.VSplitLeft(Width / Columns, &Button, &Row);
				Button.Margin(3, &Button);
				if(Scroll.RectClipped(Button))
					continue;
				bool Active = Current == I;
				bool Hover = Ui()->MouseHovered(&Button);
				Button.Draw(Active ? Highlight : Hover ? EroThemes::Blend(Card, Highlight, .24f) :
									 Card,
					IGraphics::CORNER_ALL, 6);
				CUIRect Inner, Image, Label;
				Button.Margin(Active ? 2.f : 1.f, &Inner);
				Inner.Draw(Panel.WithAlpha(1), IGraphics::CORNER_ALL, 5);
				Inner.Margin(3, &Inner);
				Inner.HSplitBottom(19, &Image, &Label);
				if(!Scroll.RectClipped(Image))
				{
					EroBg::Draw(GameClient(), Image, I, !(Active && EroBg::PhotoSlot(I)), true);
				}
				if(Active)
				{
					CUIRect Badge{Image.x + Image.w - 16, Image.y + 2, 14, 14};
					Badge.Draw(Back.WithAlpha(.78f), IGraphics::CORNER_ALL, 4);
					TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
					Ui()->DoLabel(&Badge, Active ? "\uF00C" : "\uF04B", 9, TEXTALIGN_MC);
					TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
				}
				CUIRect Star{Image.x + 2, Image.y + 2, 18, 18};
				Star.Draw(Back.WithAlpha(.81f), IGraphics::CORNER_ALL, 5);
				TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
				TextRender()->TextColor((g_Config.m_EroBgFavorites & (1 << I)) ? ColorRGBA(1, .79f, .25f) : ColorRGBA(1, 1, 1, .48f));
				Ui()->DoLabel(&Star, FontIcon::STAR, 11, TEXTALIGN_MC);
				TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
				if(Ui()->DoButtonLogic(&Stars[I], 0, &Star, BUTTONFLAG_LEFT))
					g_Config.m_EroBgFavorites ^= 1 << I;
				Ui()->DoLabel(&Label, EroBg::Name(I), 11, TEXTALIGN_MC);
				if(!Ui()->MouseHovered(&Star) && Ui()->DoButtonLogic(&Tiles[I], 0, &Button, BUTTONFLAG_LEFT) && !Active)
				{
					EroBg::Select(I);
					if(EroBg::PhotoSlot(I))
					{
						Filter = 2;
						ResetAfterDraw = true;
					}

				}
			}
			if(!Count)
			{
				auto Empty = Line(Left);
				Ui()->DoLabel(&Empty, Filter == 1 ? Localize("No favorites yet") : Localize("Import PNG"), 12, TEXTALIGN_MC);
			}
			Current = EroBg::Available(g_Config.m_EroHomeScene) ? g_Config.m_EroHomeScene : 0;
			CUIRect Settings;
			if(Split)
				Right.VSplitMid(&Settings, &Right, 10);
			else
				Right.HSplitTop(SettingsH, &Settings, &Right);
			CUIRect Rotation;
			if(WideEffects)
				Settings.VSplitRight(Settings.w * .39f, &Settings, &Rotation);
			auto Side = Group(Settings, Current == 4 ? Localize("Menu scenery") : EroBg::Name(Current));
			static CButtonContainer s_Solid, s_SolidStar;
			static int s_Previous = 0;
			CUIRect Solid{Side.x + Side.w * .47f, Side.y - 25, Side.w * .53f, 20};
			CUIRect Favorite;
			Solid.VSplitRight(22, &Solid, &Favorite);
			if(Tab(&s_Solid, Solid, Localize("Solid color"), Current == 4))
			{
				if(Current != 4)
					s_Previous = Current;
				EroBg::Select(Current == 4 ? (EroBg::Available(s_Previous) ? s_Previous : 0) : 4);
			}
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			TextRender()->TextColor((g_Config.m_EroBgFavorites & (1 << 4)) ? Highlight : Live.m_Text.WithAlpha(.5f));
			Ui()->DoLabel(&Favorite, FontIcon::STAR, 11, TEXTALIGN_MC);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			TextRender()->TextColor(OldInk);
			if(Ui()->DoButtonLogic(&s_SolidStar, 0, &Favorite, BUTTONFLAG_LEFT))
				g_Config.m_EroBgFavorites ^= 1 << 4;
			Row = Line(Side);
			Row.VSplitMid(&Button, &Row, 4);
			if(Tab(&PreviewId, Button, Localize("Preview"), false))
				EroBg::Fullscreen = true;
			if(EroBrowserStyle::Disclosure(Ui(), &Collapse, Row, Localize("Effects"), !Folded))
				EroMemory::Set(21, Folded = !Folded);
			if(!Folded)
			{
				const char *Effects[] = {Localize("No effect"), g_Config.m_TcMenuTheme >= 23 ? Localize("Season") : Localize("Petals"), Localize("Snow"), Localize("Rain"), Localize("Fireflies"), Localize("Stars"), Localize("Leaves")};
				for(int i = 0; i < 7; i++)
				{
					if(i % 3 == 0)
						Row = Line(Side, 19);
					Row.VSplitLeft(Side.w / 3, &Button, &Row);
					Button.VMargin(1, &Button);
					if(Tab(&Modes[i], Button, Effects[i], g_Config.m_EroBgEffect == i))
						g_Config.m_EroBgEffect = i;
				}
				Control(Side, Localize("Home effects intensity"), g_Config.m_EroHomeEffects, 0, 100, "%");
				Control(Side, Localize("Speed"), g_Config.m_EroBgSpeed, 10, 200, "%");
				Control(Side, Localize("Effect opacity"), g_Config.m_EroBgAlpha, 0, 100, "%");
				if(g_Config.m_EroQuiet)
				{
					auto Info = Line(Side, 14);
					Ui()->DoLabel(&Info, Localize("Background effects disabled by Accessibility"), 10, TEXTALIGN_MC);
				}
			}
			if(WideEffects)
			{
				Rotation.VSplitLeft(9, nullptr, &Rotation);
				Side = Group(Rotation, Localize("Rotate favorites"));
			}
			else
			{
				auto Caption = Line(Side, 15);
				Ui()->DoLabel(&Caption, Localize("Rotate favorites"), 11, TEXTALIGN_ML);
			}
			const char *Intervals[] = {Localize("Rotation off"), Localize("On startup"), Localize("15 min"), Localize("30 min")};
			Choices(Side, Cycle, Intervals, 4, g_Config.m_EroBgCycle, 2);
			if(Custom && EroBg::PhotoSlot(Current) && g_Config.m_EroHomeScene == Current)
			{
				Side = Group(Line(Right, 362), Localize("Image"));
				const char *FitNames[] = {Localize("Fill"), Localize("Fit"), Localize("Stretch")};
				int Old[] = {g_Config.m_EroBgFit, g_Config.m_EroBgLight, g_Config.m_EroBgShade, g_Config.m_EroBgOpacity, g_Config.m_EroBgZoom, g_Config.m_EroBgX, g_Config.m_EroBgY};
				Choices(Side, Fit, FitNames, 3, g_Config.m_EroBgFit, 3);
				Control(Side, Localize("Brightness"), g_Config.m_EroBgLight, 10, 150, "%");
				Control(Side, Localize("Darkening"), g_Config.m_EroBgShade, 0, 100, "%");
				Control(Side, Localize("Opacity"), g_Config.m_EroBgOpacity, 0, 100, "%");
				Control(Side, Localize("Zoom"), g_Config.m_EroBgZoom, 50, 200, "%");
				Control(Side, "X", g_Config.m_EroBgX, 0, 100, "%");
				Control(Side, "Y", g_Config.m_EroBgY, 0, 100, "%");
				Row = Line(Side);
				Row.VSplitMid(&Button, &Row, 5);
				if(ResetIcon(&ResetId, Button, Localize("Reset")))
				{
					g_Config.m_EroBgFit = g_Config.m_EroBgShade = 0;
					g_Config.m_EroBgLight = g_Config.m_EroBgOpacity = g_Config.m_EroBgZoom = 100;
					g_Config.m_EroBgX = g_Config.m_EroBgY = 50;
				}
				if(Old[0] != g_Config.m_EroBgFit || Old[1] != g_Config.m_EroBgLight || Old[2] != g_Config.m_EroBgShade || Old[3] != g_Config.m_EroBgOpacity || Old[4] != g_Config.m_EroBgZoom || Old[5] != g_Config.m_EroBgX || Old[6] != g_Config.m_EroBgY)
					EroBg::Save();
				if(Tab(&DeleteId, Row, Localize("Delete"), false))
				{
					EroBg::PendingSlot = Current;
					EroBg::Pending = EroBg::ETask::REMOVE;
					ResetAfterDraw = true;
				}
			}
			Scroll.End();
			if(ResetAfterDraw)
			{
				Scroll.Reset();
			}
		}
		else if(s_Section == 5)
		{
			using namespace EroSession;
			const auto &History = *SavedRuns;
			static CScrollRegion Scroll;
			static CButtonContainer Buttons[16];
			static float Hover[16]{};
			static int Selected = -1;
			int &Page = EroMemory::Index(EroMemory::SESSION_PAGE, 10000);
			bool List = EroMemory::Flag(23);
			static double LastOpen = -1, Start = 0;
			if(Now - LastOpen > .28)
			{
				Start = Now;
				ConfirmHistoryDelete = false;
			}
			LastOpen = Now;
			auto Action = [&](int Id, CUIRect R, const char *Label, bool Active = false) {
				float Target = Ui()->MouseHovered(&R) ? 1.f : 0.f;
				float Step = g_Config.m_EroTransitions ? std::min(1.f, Dt / .12f) : 1.f;
				Hover[Id] += std::clamp(Target - Hover[Id], -Step, Step);
				const float Press = EroBrowserStyle::Feedback(Ui(), &Buttons[Id], R);
				R.Draw(EroThemes::Blend(Card, Highlight, (Active ? .24f : .025f) + .08f * Hover[Id] + .14f * Press), IGraphics::CORNER_ALL, 5);
				if(Label)
					Ui()->DoLabel(&R, Label, 11, TEXTALIGN_MC);
				if(!Ui()->DoButtonLogic(&Buttons[Id], 0, &R, BUTTONFLAG_LEFT))
					return false;
				SessionSound(SOUND_CHAT_CLIENT);
				Start = Now;
				return true;
			};
			auto Duration = [](char *Out, int Size, int64_t Ms) {
				int64_t S = Ms / 1000;
				str_format(Out, Size, "%02d:%02d:%02d", int(S / 3600), int(S / 60 % 60), int(S % 60));
			};
			CUIRect Bounds = MainView;
			const auto SessionStyle = EroBrowserStyle::ScrollStyle();
			Scroll.Begin(&MainView, &SessionStyle);
			CUIRect Body = MainView;
			Body.w = std::min(Body.w, 810.f);
			bool Small = Body.w < 536;
			static bool Details = false;
			const float RegularHeight = Subpage == 1 && !Details ? (Small ? 155.f : 98.f) : Small ? 445.f : 375.f;
			Body.h = 2400;
			if(Subpage == 3)
			{
			static CButtonContainer Options[NUM_OPTIONS], Earlier, Later;
			static int Offset = 0;
			const char *apOptions[] = {"Run Review", "Finish summary", "Quick Return", "Session Recovery", "Map Vote Preview"};
			const char *apHelp[] = {
				"Local timer and observed freezes only. Missing data is marked with a dash.",
				"Show a six-second summary after a server-confirmed finish.",
				"Offer a manual return after connection loss. Position depends on the server.",
				"Save an absolute checkpoint every 15 seconds. Offline time is excluded.",
				"Show local visits and recorded results for recognized map votes."};
			CUIRect OptionRow;
			const int Columns = Small ? 1 : 2;
			for(int I = 0; I < NUM_OPTIONS; ++I)
			{
				if(I % Columns == 0)
					OptionRow = Line(Body, 21);
				CUIRect Cell;
				OptionRow.VSplitLeft(Body.w / Columns, &Cell, &OptionRow);
				Cell.VMargin(4, &Cell);
				EroBrowserStyle::SwitchRow(Ui(), &Options[I], Cell, Localize(apOptions[I]), Enabled[I]);
				if(Ui()->DoButtonLogic(&Options[I], 0, &Cell, BUTTONFLAG_LEFT))
				{
					Enabled[I] = !Enabled[I];
					if(I == REVIEW && !Enabled[I])
					{
						Interrupt(false);
						Tracker = {};
						SummaryUntil = 0;
					}
					if(I == QUICK_RETURN && !Enabled[I])
						Offer = false;
					if(I == RECOVERY)
						NextSave = EroSession::Now() + (Enabled[I] ? 15000 : 60000);
					Save(Storage());
				}
				if(g_Config.m_EroSmartHints && Ui()->MouseHovered(&Cell))
					GameClient()->m_Tooltips.DoToolTip(&Options[I], &Cell, Localize(apHelp[I]), 265.f);
			}
			if(Restored)
			{
				auto Status = Line(Body, 17);
				Ui()->DoLabel(&Status, Localize("Session restored from the last checkpoint."), 11, TEXTALIGN_ML);
			}
			if(Enabled[REVIEW])
			{
				const bool LiveAttempt = Tracker.Active();
				const int TotalRuns = Reviews.m_Count + int(LiveAttempt);
				auto HeaderRow = Line(Body, 21);
				CUIRect Prev, Next;
				HeaderRow.VSplitRight(28, &HeaderRow, &Next);
				HeaderRow.VSplitRight(30, &HeaderRow, &Prev);
				if(Offset > 0 && Tab(&Earlier, Prev, "‹", false))
					--Offset;
				if(Offset + 1 < TotalRuns && Tab(&Later, Next, "›", false))
					++Offset;
				Offset = std::clamp(Offset, 0, std::max(0, TotalRuns - 1));
				if(!TotalRuns)
					Ui()->DoLabel(&HeaderRow, Localize("Waiting for a race timer or finish."), 11, TEXTALIGN_ML);
				else
				{
					const int Index = Offset - int(LiveAttempt);
					const auto &A = Index < 0 ? Tracker.m_Run : Reviews.m_aRuns[Index];
					char aLine[320], aElapsed[32] = "—", aFinish[32] = "—", aFrozen[64] = "—", aRestart[16] = "—";
					if(A.m_Elapsed >= 0)
						str_format(aElapsed, sizeof(aElapsed), Localize("%.2f s"), A.m_Elapsed / 1000.);
					if(A.m_Finish)
						str_format(aFinish, sizeof(aFinish), Localize("%.3f s"), A.m_Finish / 1000.);
					if(A.m_Freezes >= 0)
						str_format(aFrozen, sizeof(aFrozen), Localize("%d · %.2f s"), A.m_Freezes, A.m_FrozenMs / 1000.);
					if(A.m_Restarts >= 0)
						str_format(aRestart, sizeof(aRestart), "%d", A.m_Restarts);
					str_format(aLine, sizeof(aLine), "%d/%d   %s · %s", Offset + 1, TotalRuns, A.m_aMap, Localize(Index < 0 ? "Active" : A.m_Finish ? "Finished" : "Interrupted"));
					Ui()->DoLabel(&HeaderRow, aLine, 12, TEXTALIGN_ML);
					auto Detail = [&](const char *pText) {
						auto R = Line(Body, 16);
						Ui()->DoLabel(&R, pText, 11, TEXTALIGN_ML);
					};
					str_format(aLine, sizeof(aLine), Localize("Attempt %s · Finish %s"), aElapsed, aFinish);
					Detail(aLine);
					str_format(aLine, sizeof(aLine), Localize("Freezes %s · Restarts %s"), aFrozen, aRestart);
					Detail(aLine);
					for(int I = Index + 1; I < Reviews.m_Count; ++I)
					{
						const auto &Previous = Reviews.m_aRuns[I];
						if(str_comp(A.m_aMap, Previous.m_aMap) || (A.m_Finish && !Previous.m_Finish) || (!A.m_Finish && Previous.m_Elapsed < 0))
							continue;
						const int Delta = A.m_Finish ? A.m_Finish - Previous.m_Finish : A.m_Elapsed - Previous.m_Elapsed;
						str_format(aLine, sizeof(aLine), Localize(A.m_Finish ? "Previous finish · %+.3f s" : "Previous attempt · %+.3f s"), Delta / 1000.);
						Detail(aLine);
						break;
					}
				}
			}
			}
			Scroll.AddRect(CUIRect{MainView.x, MainView.y, Body.w, Body.y - MainView.y + (Subpage == 3 ? 24.f : RegularHeight)});
			if(Subpage != 3)
			{
			if(Recovered || Limited || EroSession::Error)
			{
				CUIRect Warning;
				Body.HSplitTop(23, &Warning, &Body);
				Ui()->DoLabel(&Warning, EroSession::Error ? Localize("History file error") : Limited ? Localize("History size limit reached. Older sessions may be omitted.") : Localize("Damaged history archived as .bad. Recording resumed."), 11, TEXTALIGN_ML);
			}
			const auto &Run = Selected < 0 ? Current : *History[Selected];
			const auto Total = Run.Duration();
			if(Subpage == 1)
			{
			char Values[4][48]{}, Extra[4][80]{};
			Duration(Values[0], 48, Total);
			str_format(Values[1], 48, "%d", int(Run.m_Totals.size()));
			if(Run.m_Samples)
				str_format(Values[2], 48, "%.0f ms", double(Run.m_Sum) / Run.m_Samples);
			else
				str_copy(Values[2], "—");
			str_format(Values[3], 48, "%d", Run.m_Connections);
			str_copy(Extra[0], Selected < 0 ? Localize("This session") : Run.m_Date);
			const auto Wins = Run.m_Wins;
			str_format(Extra[1], 80, Localize("Finishes: %lld"), (long long)Wins);
			if(Run.m_Samples)
				str_format(Extra[2], 80, Localize("Peak: %d ms"), Run.m_Max);
			else
				str_copy(Extra[2], Localize("No samples"));
			str_format(Extra[3], 80, Localize("Reconnects: %d"), Run.m_Returns);
			const char *Labels[] = {Localize("Online time"), Localize("Unique maps"), Localize("Average ping"), Localize("Connections")};
			int Cols = Small ? 2 : 4;
			float W = (Body.w + 6) / Cols;
			CUIRect Row;
			for(int i = 0; i < 4; i++)
			{
				if(i % Cols == 0)
					Row = Line(Body, Details ? 65 : 49);
				CUIRect Box{Row.x + W * (i % Cols), Row.y, W - 6, Row.h};
				static char Previous[4][48]{};
				static double Changed[4]{};
				if(i && str_comp(Previous[i], Values[i]))
				{
					str_copy(Previous[i], Values[i]);
					Changed[i] = Now;
				}
				float Pulse = g_Config.m_EroTransitions && i ? std::clamp(1.f - float((Now - Changed[i]) / .16), 0.f, 1.f) : 0.f;
				Box.Draw(EroThemes::Blend(Panel, Highlight, .12f * Pulse), IGraphics::CORNER_ALL, 7);
				Box.VMargin(9, &Box);
				Box.HMargin(3, &Box);
				CUIRect L;
				Box.HSplitTop(16, &L, &Box);
				Ui()->DoLabel(&L, Labels[i], 11, TEXTALIGN_ML);
				Box.HSplitTop(26, &L, &Box);
				auto Old = TextRender()->GetTextColor();
				TextRender()->TextColor(EroBrowserStyle::SettingsInk(Highlight, Panel));
				Ui()->DoLabel(&L, Values[i], 18, TEXTALIGN_ML);
				TextRender()->TextColor(Old);
				if(Details)
					Ui()->DoLabel(&Box, Extra[i], 10, TEXTALIGN_ML);
			}
			}
			static CButtonContainer Summary;
			if(Subpage == 1 && EroBrowserStyle::Disclosure(Ui(), &Summary, Line(Body, 22), Localize("Details"), Details))
				Details = !Details;
			if(Subpage != 1 || Details)
			{
			auto Bar = Line(Body, 26);
			CUIRect Btn;
			Bar.VSplitLeft(Bar.w * .31f, &Btn, &Bar);
			if(Action(0, Btn, Localize("This session"), !List && Selected < 0))
			{
				Selected = -1;
				List = false;
				Page = 0;
				ConfirmHistoryDelete = false;
			}
			Bar.VSplitLeft(5, nullptr, &Bar);
			Bar.VSplitLeft(Bar.w * .49f, &Btn, &Bar);
			if(Action(1, Btn, Localize("Last 20 sessions"), List))
			{
				List = true;
				Page = 0;
				ConfirmHistoryDelete = false;
			}
			Bar.VSplitLeft(5, nullptr, &Bar);
			if(Action(2, Bar, Sounds ? Localize("Sound on") : Localize("Sound off"), Sounds))
			{
				Sounds = !Sounds;
				Save(Storage());
				if(Sounds)
					SessionSound(SOUND_CHAT_SERVER);
			}
			bool Aggregate = EroMemory::Flag(24);
			if(Subpage == 2)
			{
			auto Area = Line(Body, 206);
			auto Table = Group(Area, List ? Localize("Select a session") : Localize("Map history"));
			if(!List)
			{
				CUIRect Mode{Area.x + Area.w - 95, Area.y + 5, 85, 23};
				if(Action(13, Mode, Aggregate ? Localize("By map") : Localize("By visit"), Aggregate))
				{
					Aggregate = !Aggregate;
					Page = 0;
				}
			}
			const auto &Visits = Aggregate ? Run.m_Totals : Run.m_Maps;
			int Count = List ? int(History.size()) : int(Visits.size());
			int Pages = std::max(1, (Count + 4) / 5);
			Page = std::min(Page, Pages - 1);

			if(!Count)
				Ui()->DoLabel(&Table, List ? Localize("No previous sessions") : Localize("Join a server to start"), 12, TEXTALIGN_MC);
			for(int i = 0; i < 5 && Page * 5 + i < Count; i++)
			{
				int Id = Page * 5 + i;
				auto Item = Line(Table, 27);
				char Clock[40], Detail[64];
				const char *Name;
				if(List)
				{
					const auto &Past = *History[Id];
					Name = Past.m_Date;
					Duration(Clock, sizeof(Clock), Past.Duration());
					str_format(Detail, sizeof(Detail), Localize("Visits: %d"), int(Past.m_Maps.size()));
					if(Action(i + 3, Item, nullptr, Selected == Id))
					{
						Selected = Id;
						List = false;
						Page = 0;
						ConfirmHistoryDelete = false;
						break;
					}
				}
				else
				{
					const auto &Visit = Visits[Count - 1 - Id];
					Name = Visit.m_Name;
					Duration(Clock, sizeof(Clock), Visit.m_Ms);
					str_format(Detail, sizeof(Detail), Localize("Finishes: %lld"), (long long)Visit.m_Finishes);
					float Step = g_Config.m_EroTransitions ? std::min(1.f, Dt / .12f) : 1.f;
					Hover[i + 3] += std::clamp((Ui()->MouseHovered(&Item) ? 1.f : 0.f) - Hover[i + 3], -Step, Step);
					EroBrowserStyle::SettingsListRow(Ui(), &Buttons[i + 3], Item);
					if(Total && Visit.m_Ms)
						CUIRect{Item.x + 5, Item.y + 24, float((Item.w - 10) * double(Visit.m_Ms) / Total), 2}.Draw(Highlight, 0, 0);
				}
				Item.VMargin(8, &Item);
				CUIRect Time, Stats;
				Item.VSplitRight(73, &Item, &Time);
				Item.VSplitRight(std::min(110.f, Item.w * .44f), &Item, &Stats);
				Ui()->DoLabel(&Item, Name, 11, TEXTALIGN_ML);
				Ui()->DoLabel(&Stats, Detail, 10, TEXTALIGN_MC);
				Ui()->DoLabel(&Time, Clock, 11, TEXTALIGN_MR);
			}
			auto Footer = Line(Body, 25);
			CUIRect Clear;
			Footer.VSplitRight(std::min(178.f, Footer.w * .49f), &Footer, &Clear);
			if(History.size() || Reviews.m_Count)
			{
				if(!ConfirmHistoryDelete)
				{
					if(Action(8, Clear, Localize("Clear past sessions")))
						ConfirmHistoryDelete = true;
				}
				else
				{
					CUIRect Cancel;
					Clear.VSplitMid(&Clear, &Cancel, 4);
					if(Action(9, Clear, Localize("Delete")))
					{
						SavedRuns = std::make_shared<CRuns>();
						Reviews = {};
						SummaryUntil = 0;
						Selected = -1;
						List = false;
						Page = 0;
						ConfirmHistoryDelete = false;
						Save(Storage());
						SessionSound(SOUND_CHAT_HIGHLIGHT);
					}
					if(Action(10, Cancel, Localize("Cancel")))
						ConfirmHistoryDelete = false;
				}
			}
			if(Pages > 1)
			{
				Footer.VSplitLeft(26, &Btn, &Footer);
				if(Action(11, Btn, "<"))
					Page = std::max(0, Page - 1);
				Footer.VSplitLeft(std::min(72.f, Footer.w - 26), &Btn, &Footer);
				char Buf[32];
				str_format(Buf, sizeof(Buf), "%d / %d", Page + 1, Pages);
				Ui()->DoLabel(&Btn, Buf, 11, TEXTALIGN_MC);
				Footer.VSplitLeft(26, &Btn, nullptr);
				if(Action(12, Btn, ">"))
					Page = std::min(Pages - 1, Page + 1);
			}

			}
			EroMemory::Set(24, Aggregate);
			}
			}
			if(g_Config.m_EroTransitions && Now - Start < .14)
				Bounds.Draw(Back.WithAlpha(.55f * (1 - float((Now - Start) / .14))), 0, 0);
			Scroll.End();
			EroMemory::Set(23, List);
		}
		else if(Folder == 23)
		{
			static CScrollRegion KeyScroll;
			auto Style = EroBrowserStyle::ScrollStyle();
			KeyScroll.Begin(&MainView, &Style);
			CUIRect Binding, Messages;
			const bool Wide = EroBrowserStyle::SettingsColumns(MainView, Binding, Messages);
			if(!Wide)
			{
				Binding = MainView;
				Messages = MainView;
				Messages.y += 154;
			}
			Binding.h = 146;
			Messages.h = 302;
			KeyScroll.AddRect(Binding);
			KeyScroll.AddRect(Messages);
			auto Keys = Group(Binding, Localize("Key bindings"));
			ReadShortcut(Line(Keys), 0, Localize("Chat cursor"), "ero_chat_cursor");
			ReadShortcut(Line(Keys), 1, Localize("Open player list"), nullptr);
			ReadShortcut(Line(Keys), 6, Localize("Why did I lag?"), "ero_why_lag");
			static CButtonContainer Controls;
			if(Tab(&Controls, Line(Keys, 21), Localize("Controls"), false))
				g_Config.m_UiSettingsPage = SETTINGS_CONTROLS;
			auto Body = Group(Messages, Localize("Quick messages"));
			static CLineInput Inputs[4];
			for(int i = 0; i < 4; ++i)
			{
				Inputs[i].SetBuffer(EroTeam::Message(i), sizeof(g_Config.m_EroTeamMsg1));
				char aName[64];
				str_format(aName, sizeof(aName), "%s %d", Localize("Team"), i + 1);
				ReadShortcut(Line(Body), i + 2, aName, EroTeam::Commands[i]);
				auto Input = Line(Body);
				Ui()->DoEditBox(&Inputs[i], &Input, 12, IGraphics::CORNER_ALL, {}, &Card);
			}
			FitLabel(Line(Body, 16), Localize("Send by key in numbered teams only"), 10, TEXTALIGN_MC);
			KeyScroll.End();
		}
		else
		{
			static CButtonContainer s_Mode;
			CUIRect Settings = MainView, Row;
			EroBrowserStyle::SettingsCard(Settings);
			Settings.Margin(10, &Settings);
			auto CompactButton = [&](CButtonContainer *pId, const char *pTitle, bool Active, CUIRect R) { return NavButton(pId, R, pTitle, Active); };
			static CScrollRegion s_Scroll;
			const auto Style = EroBrowserStyle::ScrollStyle();
			s_Scroll.Begin(&Settings, &Style);
			CUIRect Content = Settings;
			auto NextRow = [&](float Height) {
				CUIRect R{Content.x, Content.y, Content.w, Height};
				Content.y += Height + 4;
				s_Scroll.AddRect(R);
				return R;
			};
			if(Subpage == 1)
			{
			Row = NextRow(25);
			CUIRect Classic, Modern;
			Row.VSplitMid(&Classic, &Modern, 4);
			static CButtonContainer s_Classic;
			if(CompactButton(&s_Classic, Localize("Classic"), !g_Config.m_EroChat, Classic))
				g_Config.m_EroChat = 0;
			if(CompactButton(&s_Mode, "Ero Chat 2.0", g_Config.m_EroChat, Modern))
				g_Config.m_EroChat = 1;
			static CButtonContainer Edit, Keys;
			if(g_Config.m_EroChat)
			{
				ConfigureHud(&Edit, NextRow(25), 13);
				static CButtonContainer Fold;
				if(Tab(&Fold, NextRow(24), Localize("Auto-hide inactive chat"), !EroMemory::Flag(59)))
					EroMemory::Set(59, !EroMemory::Flag(59));
			}
			if(Tab(&Keys, NextRow(24), Localize("Key bindings"), false))
				Navigate(23);
			}
			auto &Translator = GameClient()->m_Translate;
			static CButtonContainer s_Consent, s_Incoming, s_Outgoing;
			auto TranslationButton = [&](CButtonContainer &ButtonId, const char *pTitle, bool Active, const char *pHint) {
				const auto ButtonRow = NextRow(25);
				if(g_Config.m_EroSmartHints && Ui()->MouseHovered(&ButtonRow))
					GameClient()->m_Tooltips.DoToolTip(&ButtonId, &ButtonRow, Localize(pHint), 265.f);
				return CompactButton(&ButtonId, Localize(pTitle), Active, ButtonRow);
			};
			if(Subpage == 2)
			{
				auto Note = [&](const char *pText) {
					const float Height = TextRender()->TextBoundingBox(11.f, pText, -1, Content.w).m_H;
					const auto TextRow = NextRow(Height + 3.f);
					Ui()->DoLabel(&TextRow, pText, 11.f, TEXTALIGN_TL, {.m_MaxWidth = TextRow.w});
				};
				Note(Localize("Trusted LibreTranslate URL · no keys"));
				static CLineInput s_Endpoint(g_Config.m_TcTranslateEndpoint, sizeof(g_Config.m_TcTranslateEndpoint));
				s_Endpoint.SetEmptyText("http://127.0.0.1:5000/translate");
				Row = NextRow(24);
				if(Ui()->DoEditBox(&s_Endpoint, &Row, 11.f))
					Translator.Disable();
				if(!Translator.Enabled())
				{
					Note(Localize("The server operator sees your IP and the text sent for translation. Use a trusted server and keep secrets out of chat."));
					Note(Localize("Public messages and your drafts, including team drafts, may be sent. Incoming team and private messages are excluded."));
					if(ValidTranslationEndpoint(g_Config.m_TcTranslateEndpoint))
					{
						Note(g_Config.m_TcTranslateEndpoint);
						if(TranslationButton(s_Consent, "Allow for this session", false, "Start in manual mode. Automatic translation and draft previews are separate options."))
							Translator.Enable();
					}
					else
						Note(Localize("Enter a full HTTPS URL ending in /translate. HTTP is allowed on 127.0.0.1."));
				}
				else
				{
					if(TranslationButton(s_Consent, "Disable translation", true, "Withdraw consent and cancel pending translations."))
						Translator.Disable();
					const auto &Languages = g_vTranslateLanguages;
					static std::vector<const char *> s_vLanguageNames;
					s_vLanguageNames.clear();
					for(const auto &Language : Languages)
						s_vLanguageNames.push_back(Localize(Language.m_pName));
					static CUi::SDropDownState s_aTargets[2];
					static CScrollRegion s_aTargetScroll[2];
					auto SelectTarget = [&](int Idx, const char *pTitle, auto &aCode) {
						Note(pTitle);
						auto &DropDown = s_aTargets[Idx];
						DropDown.m_SelectionPopupContext.m_pScrollRegion = &s_aTargetScroll[Idx];
						Row = NextRow(23);
						const int Current = TranslateLanguageIndex(Languages, aCode);
						const int Choice = Ui()->DoDropDown(&Row, Current, s_vLanguageNames.data(), (int)s_vLanguageNames.size(), DropDown);
						if(Choice != Current && Choice >= 0 && Choice < (int)Languages.size())
							str_copy(aCode, Languages[Choice].m_pCode);
					};
					CUIRect Incoming, Outgoing;
					const bool Dual = EroBrowserStyle::SettingsColumns(Content, Incoming, Outgoing);
					if(Dual)
						Content = Incoming;
					SelectTarget(0, Localize("Incoming language"), g_Config.m_TcTranslateTarget);
					if(TranslationButton(s_Incoming, g_Config.m_TcTranslateAuto ? "Incoming · Automatic" : "Incoming · Manual",
						   g_Config.m_TcTranslateAuto, "Automatic mode sends each eligible public message to the translation server."))
						g_Config.m_TcTranslateAuto ^= 1;
					Note(Localize("Ctrl+T in chat translates the latest public message. The original stays below it."));
					if(Dual)
						Content = Outgoing;
					SelectTarget(1, Localize("Outgoing language"), g_Config.m_TcTranslateOutgoingTarget);
					if(TranslationButton(s_Outgoing, g_Config.m_TcTranslateOutgoing ? "Draft translation · On" : "Draft translation · Off",
						   g_Config.m_TcTranslateOutgoing, "Enter sends the draft to the translation server for review before posting."))
						g_Config.m_TcTranslateOutgoing ^= 1;
					if(g_Config.m_TcTranslateOutgoing)
						Note(Localize("Enter previews a translation. Ctrl+Enter posts it. Esc returns to the draft."));
				}
			}
			s_Scroll.End();
		}
		}
		TextRender()->TextOutlineColor(OldOutline);
		TextRender()->TextColor(OldInk);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_PROFILES) // TClient
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_GENERAL);
		RenderSettingsTClientProfiles(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_CONFIGS) // TClient
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_PLAYER);
		RenderSettingsTClientConfigs(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_CREDITS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_CREDITS);
		RenderSettingsCredits(MainView);
	}
	else if(g_Config.m_UiSettingsPage == SETTINGS_ERO_CREDITS)
	{
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_SETTINGS_CREDITS);
		MainView.Margin(10, &MainView);
		CUIRect Title;
		MainView.HSplitTop(44, &Title, &MainView);
		Ui()->DoLabel(&Title, Localize("Ero Credits"), 24, TEXTALIGN_ML);
		MainView.HSplitTop(38, &Title, &MainView);
		Ui()->DoLabel(&Title, Localize("BestClient — inspiration for Ero Presence. EroClient uses its own implementation and visual identity."), 11, TEXTALIGN_ML, {.m_MaxWidth = Title.w});
		static CScrollRegion Scroll;
		const auto Style = EroBrowserStyle::ScrollStyle();
		Scroll.Begin(&MainView, &Style);
		const double Now = double(time_get()) / time_freq();
		static double s_LastCry = -2;
		static double s_aJumpStart[std::size(EroCredits::s_aContributors)]{};
		for(size_t i = 0; i < std::size(EroCredits::s_aContributors); ++i)
		{
			const auto &Person = EroCredits::s_aContributors[i];
			const bool Stacked = MainView.w < 390;
			CUIRect Card, Portrait, Text, Row;
			MainView.HSplitTop(Stacked ? 340 : 200, &Card, &MainView);
			MainView.HSplitTop(8, nullptr, &MainView);
			Card.w = std::min(Card.w, 700.f);
			Scroll.AddRect(Card);
			if(Scroll.RectClipped(Card))
				continue;
			Card.Draw(NavBackground, IGraphics::CORNER_ALL, 10);
			Card.Margin(14, &Card);
			if(Stacked)
				Card.HSplitTop(138, &Portrait, &Text);
			else
				Card.VSplitLeft(std::min(172.f, Card.w * .32f), &Portrait, &Text);
			Portrait.HSplitBottom(24, &Portrait, &Row);
			TextRender()->TextColor(NavTheme.m_Text.WithAlpha(.72f));
			Ui()->DoLabel(&Row, Localize("Click the tee"), 10, TEXTALIGN_MC);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
			const float Size = std::min({105.f, Portrait.w * .78f, Portrait.h * .68f});
			const vec2 Center = Portrait.Center() + vec2(0, 9);
			CUIRect Hit{Center.x - Size / 2, Center.y - Size / 2, Size, Size};
			const bool Hover = Ui()->MouseHovered(&Hit);
			if(Ui()->DoButtonLogic(&s_aJumpStart[i], 0, &Hit, BUTTONFLAG_LEFT))
			{
				s_aJumpStart[i] = Now;
				if(Now - s_LastCry >= 1.0 && g_Config.m_SndEnable && g_Config.m_SndGame && g_Config.m_SndVolume && g_Config.m_SndGameVolume)
				{
					GameClient()->m_Sounds.Play(CSounds::CHN_GLOBAL, SOUND_PLAYER_PAIN_LONG, .8f);
					s_LastCry = Now;
				}
			}
			const float Phase = s_aJumpStart[i] > 0 ? std::clamp(float((Now - s_aJumpStart[i]) / .42), 0.f, 1.f) : 1.f;
			const vec2 Pos = Center - vec2(0, Size * .96f * Phase * (1 - Phase));
			const vec2 Look = Ui()->MousePos() - Pos;
			CTeeRenderInfo Info;
			Info.Apply(GameClient()->m_Skins.CreditPreview(Person.m_pSkin));
			Info.ApplyColors(Person.m_CustomColors, Person.m_Body, Person.m_Feet);
			Info.m_Size = Size;
			RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, Phase < 1 ? EMOTE_SURPRISE : Hover ? EMOTE_HAPPY : EMOTE_NORMAL, Look / std::max(length(Look), 1.f), Pos);

			Text.VSplitLeft(Stacked ? 0 : 10, nullptr, &Text);
			Text.HSplitTop(34, &Row, &Text);
			Ui()->DoLabel(&Row, Person.m_pName, 21, TEXTALIGN_ML);
			Text.HSplitTop(23, &Row, &Text);
			TextRender()->TextColor(NavTheme.m_Accent);
			Ui()->DoLabel(&Row, Localize(Person.m_pRole), 15, TEXTALIGN_ML);
			Text.HSplitTop(20, &Row, &Text);
			TextRender()->TextColor(NavTheme.m_Text.WithAlpha(.72f));
			Ui()->DoLabel(&Row, Localize(Person.m_pDate), 11, TEXTALIGN_ML);
			TextRender()->TextColor(TextRender()->DefaultTextColor());
			Text.HSplitTop(9, nullptr, &Text);
			Ui()->DoLabel(&Text, Localize(Person.m_pThanks), 13, TEXTALIGN_TL, {.m_MaxWidth = Text.w});
		}
		Scroll.End();
	}
	else
	{
		dbg_assert_failed("ui_settings_page invalid");
	}

	static EroBrowserStyle::CPageFade s_SettingsFade;
	s_SettingsFade.Draw(PageBounds, PageKey);

	if(NeedRestart)
	{
		CUIRect RestartWarning, RestartButton;
		RestartBar.VSplitRight(125.0f, &RestartWarning, &RestartButton);
		RestartWarning.VSplitRight(10.0f, &RestartWarning, nullptr);
		if(m_NeedRestartUpdate)
		{
			TextRender()->TextColor(1.0f, 0.4f, 0.4f, 1.0f);
			Ui()->DoLabel(&RestartWarning, Localize("DDNet Client needs to be restarted to complete update!"), 14.0f, TEXTALIGN_ML);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		}
		else
		{
			Ui()->DoLabel(&RestartWarning, Localize("You must restart the game for all settings to take effect."), 14.0f, TEXTALIGN_ML);
		}

		static CButtonContainer s_RestartButton;
		if(DoButton_Menu(&s_RestartButton, Localize("Restart"), 0, &RestartButton))
		{
			if(Client()->State() == IClient::STATE_ONLINE || GameClient()->Editor()->HasUnsavedData())
			{
				m_Popup = POPUP_RESTART;
			}
			else
			{
				Client()->Restart();
			}
		}
	}
}

bool CMenus::RenderHslaScrollbars(CUIRect *pRect, unsigned int *pColor, bool Alpha, float DarkestLight)
{
	const unsigned PrevPackedColor = *pColor;
	ColorHSLA Color(*pColor, Alpha);
	const ColorHSLA OriginalColor = Color;
	const char *apLabels[] = {Localize("Hue"), Localize("Sat."), Localize("Lht."), Localize("Alpha")};
	const float SizePerEntry = 20.0f;
	const float MarginPerEntry = 5.0f;
	const float PreviewMargin = 2.5f;
	const float PreviewHeight = 40.0f + 2 * PreviewMargin;
	const float OffY = (SizePerEntry + MarginPerEntry) * (3 + (Alpha ? 1 : 0)) - PreviewHeight;

	CUIRect Preview;
	pRect->VSplitLeft(PreviewHeight, &Preview, pRect);
	Preview.HSplitTop(OffY / 2.0f, nullptr, &Preview);
	Preview.HSplitTop(PreviewHeight, &Preview, nullptr);

	Preview.Draw(ColorRGBA(0.15f, 0.15f, 0.15f, 1.0f), IGraphics::CORNER_ALL, 4.0f + PreviewMargin);
	Preview.Margin(PreviewMargin, &Preview);
	Preview.Draw(color_cast<ColorRGBA>(Color.UnclampLighting(DarkestLight)), IGraphics::CORNER_ALL, 4.0f + PreviewMargin);

	auto &&RenderHueRect = [&](CUIRect *pColorRect) {
		float CurXOff = pColorRect->x;
		const float SizeColor = pColorRect->w / 6;

		// red to yellow
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(1, 0, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		// yellow to green
		CurXOff += SizeColor;
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 1, 0, 1),
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(1, 1, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// green to turquoise
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 1, 0, 1),
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 1, 0, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// turquoise to blue
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 1, 1, 1),
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(0, 1, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// blue to purple
		{
			Graphics()->SetColor4(
				ColorRGBA(0, 0, 1, 1),
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(0, 0, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}

		CurXOff += SizeColor;
		// purple to red
		{
			Graphics()->SetColor4(
				ColorRGBA(1, 0, 1, 1),
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 0, 0, 1),
				ColorRGBA(1, 0, 1, 1));

			IGraphics::CFreeformItem Freeform(
				CurXOff, pColorRect->y,
				CurXOff + SizeColor, pColorRect->y,
				CurXOff, pColorRect->y + pColorRect->h,
				CurXOff + SizeColor, pColorRect->y + pColorRect->h);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}
	};

	auto &&RenderSaturationRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColor) {
		ColorHSLA LeftColor = color_cast<ColorHSLA>(CurColor);
		ColorHSLA RightColor = color_cast<ColorHSLA>(CurColor);

		LeftColor.s = 0.0f;
		RightColor.s = 1.0f;

		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(LeftColor);
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(RightColor);

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	auto &&RenderLightingRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColor) {
		ColorHSLA LeftColor = color_cast<ColorHSLA>(CurColor);
		ColorHSLA RightColor = color_cast<ColorHSLA>(CurColor);

		LeftColor.l = DarkestLight;
		RightColor.l = 1.0f;

		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(LeftColor);
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(RightColor);

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	auto &&RenderAlphaRect = [&](CUIRect *pColorRect, const ColorRGBA &CurColorFull) {
		const ColorRGBA LeftColorRGBA = color_cast<ColorRGBA>(color_cast<ColorHSLA>(CurColorFull).WithAlpha(0.0f));
		const ColorRGBA RightColorRGBA = color_cast<ColorRGBA>(color_cast<ColorHSLA>(CurColorFull).WithAlpha(1.0f));

		Graphics()->SetColor4(LeftColorRGBA, RightColorRGBA, RightColorRGBA, LeftColorRGBA);

		IGraphics::CFreeformItem Freeform(
			pColorRect->x, pColorRect->y,
			pColorRect->x + pColorRect->w, pColorRect->y,
			pColorRect->x, pColorRect->y + pColorRect->h,
			pColorRect->x + pColorRect->w, pColorRect->y + pColorRect->h);
		Graphics()->QuadsDrawFreeform(&Freeform, 1);
	};

	for(int i = 0; i < 3 + Alpha; i++)
	{
		CUIRect Button, Label;
		pRect->HSplitTop(SizePerEntry, &Button, pRect);
		pRect->HSplitTop(MarginPerEntry, nullptr, pRect);
		Button.VSplitLeft(140.0f, &Label, &Button);
		Label.VMargin(10.0f, &Label);

		Button.Draw(ColorRGBA(0.15f, 0.15f, 0.15f, 1.0f), IGraphics::CORNER_ALL, 1.0f);

		CUIRect Rail;
		Button.Margin(2.0f, &Rail);

		char aBuf[32];

		// Hue
		if(i == 0)
			str_format(aBuf, sizeof(aBuf), "%s: %.1f° (%03d)", apLabels[i], Color[i] * 360.0f, round_to_int(Color[i] * 255.0f));
		// Lht
		else if(i == 2)
		{
			// handle internal light clamping, see `UnclampLighting`
			float Lht = DarkestLight + Color[i] * (1.0f - DarkestLight);
			str_format(aBuf, sizeof(aBuf), "%s: %.1f%% (%03d)", apLabels[i], Lht * 100.0f, round_to_int(Color[i] * 255.0f));
		}
		// Sat and Alpha
		else
			str_format(aBuf, sizeof(aBuf), "%s: %.1f%% (%03d)", apLabels[i], Color[i] * 100.0f, round_to_int(Color[i] * 255.0f));
		Ui()->DoLabel(&Label, aBuf, 12.0f, TEXTALIGN_ML);

		ColorRGBA HandleColor;
		Graphics()->TextureClear();
		Graphics()->TrianglesBegin();
		if(i == 0)
		{
			RenderHueRect(&Rail);
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, 1.0f, 0.5f, 1.0f));
		}
		else if(i == 1)
		{
			RenderSaturationRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, 1.0f, 0.5f, 1.0f)));
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, 0.5f, 1.0f));
		}
		else if(i == 2)
		{
			RenderLightingRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, 0.5f, 1.0f)));
			HandleColor = color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, Color.l, 1.0f).UnclampLighting(DarkestLight));
		}
		else if(i == 3)
		{
			RenderAlphaRect(&Rail, color_cast<ColorRGBA>(ColorHSLA(Color.h, Color.s, Color.l, 1.0f).UnclampLighting(DarkestLight)));
			HandleColor = color_cast<ColorRGBA>(Color.UnclampLighting(DarkestLight));
		}
		Graphics()->TrianglesEnd();

		Color[i] = Ui()->DoScrollbarH(&((char *)pColor)[i], &Button, Color[i], &HandleColor);
	}

	if(OriginalColor != Color)
	{
		*pColor = Color.Pack(Alpha);
	}
	return PrevPackedColor != *pColor;
}
