/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "menus.h"

#include "ero_browser_style.h"
#include "player_country_names.h"

#include <base/str.h>

#include <engine/graphics.h>
#include <engine/shared/config.h>

#include <game/client/components/console.h>
#include <game/client/components/countryflags.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/localization.h>

#include <vector>

void CMenus::RenderSettingsPlayer(CUIRect MainView)
{
	const ColorRGBA Surface(0.115f, 0.055f, 0.082f, 0.96f);
	const ColorRGBA Field(0.075f, 0.035f, 0.054f, 0.92f);
	const ColorRGBA Hover(0.33f, 0.13f, 0.20f, 1.0f);
	const ColorRGBA Selected(0.51f, 0.16f, 0.26f, 1.0f);
	const ColorRGBA Accent(1.0f, 0.61f, 0.71f, 1.0f);

	CUIRect Profile, TabBar, PlayerTab, DummyTab, ChangeInfo;
	MainView.HSplitTop(90.0f, &Profile, &MainView);
	Profile.Draw(Surface, IGraphics::CORNER_ALL, 10.0f);
	Profile.Margin(9.0f, &Profile);
	Profile.HSplitTop(23.0f, &TabBar, &Profile);
	TabBar.VSplitLeft(std::min(230.0f, TabBar.w * 0.5f), &TabBar, &ChangeInfo);
	ChangeInfo.VSplitLeft(8.0f, nullptr, &ChangeInfo);
	TabBar.VSplitMid(&PlayerTab, &DummyTab, 4.0f);

	static CButtonContainer s_PlayerTabButton;
	if(DoButton_MenuTab(&s_PlayerTabButton, Localize("Player"), !m_Dummy, &PlayerTab, IGraphics::CORNER_ALL, nullptr, &Field, &Selected, &Hover, 6.0f))
	{
		m_Dummy = false;
	}

	static CButtonContainer s_DummyTabButton;
	if(DoButton_MenuTab(&s_DummyTabButton, Localize("Dummy"), m_Dummy, &DummyTab, IGraphics::CORNER_ALL, nullptr, &Field, &Selected, &Hover, 6.0f))
	{
		m_Dummy = true;
	}

	if(Client()->State() == IClient::STATE_ONLINE &&
		GameClient()->m_aNextChangeInfo[m_Dummy] > Client()->GameTick(m_Dummy))
	{
		char aChangeInfo[128], aTimeLeft[32];
		str_format(aTimeLeft, sizeof(aTimeLeft), Localize("%ds left"), (GameClient()->m_aNextChangeInfo[m_Dummy] - Client()->GameTick(m_Dummy) + Client()->GameTickSpeed() - 1) / Client()->GameTickSpeed());
		str_format(aChangeInfo, sizeof(aChangeInfo), "%s: %s", Localize("Player info change cooldown"), aTimeLeft);
		Ui()->DoLabel(&ChangeInfo, aChangeInfo, 10.f, TEXTALIGN_ML);
	}

	static CLineInput s_NameInput;
	static CLineInput s_ClanInput;

	int *pCountry;
	if(!m_Dummy)
	{
		pCountry = &g_Config.m_PlayerCountry;
		s_NameInput.SetBuffer(g_Config.m_PlayerName, sizeof(g_Config.m_PlayerName));
		s_NameInput.SetEmptyText(Client()->PlayerName());
		s_ClanInput.SetBuffer(g_Config.m_PlayerClan, sizeof(g_Config.m_PlayerClan));
	}
	else
	{
		pCountry = &g_Config.m_ClDummyCountry;
		s_NameInput.SetBuffer(g_Config.m_ClDummyName, sizeof(g_Config.m_ClDummyName));
		s_NameInput.SetEmptyText(Client()->DummyName());
		s_ClanInput.SetBuffer(g_Config.m_ClDummyClan, sizeof(g_Config.m_ClDummyClan));
	}

	CUIRect Name, Clan;
	Profile.HSplitTop(6.0f, nullptr, &Profile);
	Profile.VSplitMid(&Name, &Clan, 10.0f);
	auto DrawField = [&](CUIRect Rect, const char *pTitle, CLineInput *pInput) {
		CUIRect Label;
		Rect.HSplitTop(16.0f, &Label, &Rect);
		Ui()->DoLabel(&Label, pTitle, 12.0f, TEXTALIGN_ML);
		Rect.Draw(Ui()->HotItem() == pInput ? Accent : Hover, IGraphics::CORNER_ALL, 5.0f);
		Rect.Margin(1.0f, &Rect);
		if(Ui()->DoEditBox(pInput, &Rect, 14.0f, IGraphics::CORNER_ALL, {}, &Field))
			SetNeedSendInfo();
	};
	DrawField(Name, Localize("Name"), &s_NameInput);
	DrawField(Clan, Localize("Clan"), &s_ClanInput);

	MainView.HSplitTop(7.0f, nullptr, &MainView);
	MainView.Draw(Surface, IGraphics::CORNER_ALL, 10.0f);
	MainView.Margin(7.0f, &MainView);
	CUIRect Header, QuickSearch, Title, Count;
	MainView.HSplitTop(26.0f, &Header, &MainView);
	Header.VSplitRight(Header.w * 0.52f, &Title, &QuickSearch);
	Title.VSplitRight(65.0f, &Title, &Count);
	Title.VSplitLeft(5.0f, nullptr, &Title);
	Ui()->DoLabel(&Title, Localize("Countries"), 14.0f, TEXTALIGN_ML);
	QuickSearch.Draw(Field, IGraphics::CORNER_ALL, 7.0f);
	QuickSearch.VMargin(5.0f, &QuickSearch);
	QuickSearch.HMargin(2.0f, &QuickSearch);
	static CLineInputBuffered<128> s_FlagFilterInput;
	Ui()->DoEditBox_Search(&s_FlagFilterInput, &QuickSearch, 13.0f, !Ui()->IsPopupOpen() && !GameClient()->m_GameConsole.IsActive());
	MainView.HSplitTop(6.0f, nullptr, &MainView);

	class CCountryFlagEntry
	{
	public:
		const CCountryFlags::CCountryFlag *m_pFlag;
		std::optional<std::pair<int, int>> m_NameMatch;
	};
	std::vector<CCountryFlagEntry> vFilteredFlags;
	vFilteredFlags.reserve(GameClient()->m_CountryFlags.Num());
	for(size_t i = 0; i < GameClient()->m_CountryFlags.Num(); ++i)
	{
		const CCountryFlags::CCountryFlag &Entry = GameClient()->m_CountryFlags.GetByIndex(i);
		if(!s_FlagFilterInput.IsEmpty())
		{
			const char *pNameMatchEnd;
			const char *pNameMatchStart = str_utf8_find_nocase(Entry.m_aCountryCodeString, s_FlagFilterInput.GetString(), &pNameMatchEnd);
			if(pNameMatchStart != nullptr)
			{
				vFilteredFlags.emplace_back(&Entry, std::make_pair<int, int>(pNameMatchStart - Entry.m_aCountryCodeString, pNameMatchEnd - pNameMatchStart));
			}
			else
			{
				const auto Names = PlayerCountryNames::Get(Entry.m_CountryCode);
				const char *pQuery = s_FlagFilterInput.GetString();
				if(str_utf8_find_nocase(Names.m_pEnglish, pQuery) || str_utf8_find_nocase(Names.m_pRussian, pQuery))
					vFilteredFlags.emplace_back(&Entry, std::nullopt);
			}
		}
		else
		{
			vFilteredFlags.emplace_back(&Entry, std::nullopt);
		}
	}

	char aCount[32];
	str_format(aCount, sizeof(aCount), "%d / %d", (int)vFilteredFlags.size(), (int)GameClient()->m_CountryFlags.Num());
	Ui()->DoLabel(&Count, aCount, 11.0f, TEXTALIGN_MC);
	const bool Russian = str_find(g_Config.m_ClLanguagefile, "russian") != nullptr;
	int OldSelected = -1;
	static CListBox s_ListBox;
	const int Columns = std::max(1, (int)((MainView.w - 20.0f) / 51.0f));
	s_ListBox.DoStart(42.0f, vFilteredFlags.size(), Columns, 3, OldSelected, &MainView, false);

	for(size_t i = 0; i < vFilteredFlags.size(); i++)
	{
		const CCountryFlagEntry &Entry = vFilteredFlags[i];

		if(Entry.m_pFlag->m_CountryCode == *pCountry)
			OldSelected = i;

		const CListboxItem Item = s_ListBox.DoNextItem(&Entry.m_pFlag->m_CountryCode, OldSelected >= 0 && (size_t)OldSelected == i, 6.0f, false);
		if(!Item.m_Visible)
			continue;

		CUIRect Card, FlagRect, Label;
		Item.m_Rect.Margin(2.0f, &Card);
		const int *pId = &Entry.m_pFlag->m_CountryCode;
		const float Light = EroBrowserStyle::Motion(pId, Ui()->HotItem() == pId ? 1.0f : 0.0f, false, 0.13f);
		if(Item.m_Selected)
		{
			Card.Draw(Accent, IGraphics::CORNER_ALL, 6.0f);
			Card.Margin(1.0f, &Card);
		}
		Card.Draw(EroThemes::Blend(Item.m_Selected ? Selected : Field, Hover, Light * 0.8f), IGraphics::CORNER_ALL, 5.0f);
		const auto Names = PlayerCountryNames::Get(*pId);
		const char *pName = Russian ? Names.m_pRussian : Names.m_pEnglish;
		if(*pName)
			GameClient()->m_Tooltips.DoToolTip(pId, &Item.m_Rect, pName);

		Item.m_Rect.Margin(4.0f, &FlagRect);
		FlagRect.HSplitBottom(12.0f, &FlagRect, &Label);
		FlagRect.HMargin(1.0f, &FlagRect);
		FlagRect.VMargin((FlagRect.w - FlagRect.h * 2.0f) * 0.5f, &FlagRect);
		GameClient()->m_CountryFlags.Render(Entry.m_pFlag->m_CountryCode, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), FlagRect.x, FlagRect.y, FlagRect.w, FlagRect.h);

		if(Entry.m_pFlag->m_Texture.IsValid() || Entry.m_pFlag->m_CountryCode == CountryCode::DEFAULT)
		{
			SLabelProperties Props;
			Props.m_MaxWidth = Label.w - 5.0f;
			if(Entry.m_NameMatch.has_value())
			{
				const auto [MatchStart, MatchLength] = Entry.m_NameMatch.value();
				Props.m_vColorSplits.emplace_back(MatchStart, MatchLength, Accent);
			}
			Ui()->DoLabel(&Label, Entry.m_pFlag->m_aCountryCodeString, 10.0f, TEXTALIGN_MC, Props);
		}
	}

	const int NewSelected = s_ListBox.DoEnd();
	if(OldSelected != NewSelected && NewSelected >= 0 && (size_t)NewSelected < vFilteredFlags.size())
	{
		*pCountry = vFilteredFlags[NewSelected].m_pFlag->m_CountryCode;
		SetNeedSendInfo();
	}

	if(GameClient()->m_CountryFlags.Num() > 0 && vFilteredFlags.empty())
	{
		CUIRect FilterLabel, ResetButton;
		MainView.HMargin((MainView.h - (16.0f + 18.0f + 8.0f)) / 2.0f, &FilterLabel);
		FilterLabel.HSplitTop(16.0f, &FilterLabel, &ResetButton);
		ResetButton.HSplitTop(8.0f, nullptr, &ResetButton);
		ResetButton.VMargin((ResetButton.w - 200.0f) / 2.0f, &ResetButton);
		Ui()->DoLabel(&FilterLabel, Localize("No country flags match your filter criteria"), 16.0f, TEXTALIGN_MC);
		static CButtonContainer s_ResetButton;
		if(DoButton_Menu(&s_ResetButton, Localize("Reset filter"), 0, &ResetButton))
		{
			s_FlagFilterInput.Clear();
		}
	}
}
