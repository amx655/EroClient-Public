#include <game/client/components/ero_friends.h>
#include <engine/shared/ero_connect.h>
#include "ero_browser_style.h"
/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include "ero_market_assets.h"
#include "menus.h"

#include <base/dbg.h>
#include <base/log.h>
#include <base/time.h>

#include <engine/engine.h>
#include <engine/http.h>
#include <algorithm>
#include <engine/favorites.h>
#include <engine/font_icons.h>
#include <engine/friends.h>
#include <engine/gfx/image_manipulation.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/shared/jsonwriter.h>
#include <engine/shared/localization.h>
#include <engine/textrender.h>

#include <game/client/animstate.h>
#include <game/client/components/countryflags.h>
#include <game/client/gameclient.h>
#include <game/client/ui.h>
#include <game/client/ui_listbox.h>
#include <game/localization.h>

#include <map>

extern bool g_EroBrowserStyle;
extern std::string g_EroBrowserCategory;

namespace
{
	EroThemes::Palette s_BrowserTheme{};
	ColorRGBA s_BrowserCard;

	constexpr ColorRGBA MONITOR_COLORS[] = {ColorRGBA(.56f, .84f, .69f, 1), ColorRGBA(.98f, .80f, .45f, 1), ColorRGBA(.98f, .52f, .59f, 1)};
	ColorRGBA s_aTagColors[] = {ColorRGBA(1, 1, 1, 1), ColorRGBA(.68f, .55f, .91f, 1), MONITOR_COLORS[0]};
	constexpr const char *STATE_PATH = "ero-browser.json";

	struct CBrowserPreferences
	{
		std::map<std::string, bool> m_Seven;
		std::string Destination(const std::string &Address) const
		{
			auto It = m_Seven.find(Address);
			return It != m_Seven.end() && It->second ? "tw-0.7+udp://" + Address : Address;
		}
		bool m_Loaded = false, m_Hide = false, m_Notify = false;
		int m_Good = 80, m_Medium = 160;
		std::vector<std::pair<std::string, std::string>> m_Recent;
		std::map<std::string, int, std::less<>> m_Tags, m_LastStatus;
		std::array<std::string, 3> m_aPresets;
		int m_PresetSlot = 0;
		std::string m_Notice;
		std::chrono::nanoseconds m_Checked{}, m_NoticeEnd{};

		void Load(IStorage *pStorage)
		{
			if(m_Loaded)
				return;
			m_Loaded = true;
			using namespace EroMarketAssets;
			const auto Bytes = Read(pStorage, STATE_PATH, 65536);
			Json Root(JsonParse(Bytes.data(), Bytes.size()), json_value_free);
			if(!Root)
			{
				auto Address = Read(pStorage, "ero-market/last-server", NETADDR_MAXSTRSIZE);
				NETADDR Parsed;
				if(net_addr_from_str(&Parsed, Address.c_str()) == 0)
					m_Recent.emplace_back(Address, Address);
				return;
			}
			g_EroBrowserStyle = Number(*Root, "ero") != 0;
			g_EroBrowserCategory = Field(*Root, "category").substr(0, 63);
			m_Hide = Number(*Root, "hide") == 1;
			m_Notify = Number(*Root, "notify") == 1;
			const int Good = Number(*Root, "good"), Medium = Number(*Root, "medium");
			if(Good >= 10 && Medium > Good && Medium <= 500)
			{
				m_Good = Good;
				m_Medium = Medium;
			}
			m_aPresets[0] = Field(*Root, "preset");
			m_aPresets[1] = Field(*Root, "preset2");
			m_aPresets[2] = Field(*Root, "preset3");
			m_PresetSlot = std::clamp(Number(*Root, "presetSlot"), 0, 2);
			const auto &Recent = (*Root)["recent"];
			for(int I = 0; Recent.type == json_array && I < int(Recent.u.array.length) && I < 12 && m_Recent.size() < 10; ++I)
			{
				auto Address = Field(Recent[I], "address");
				NETADDR Parsed;
				if(net_addr_from_str(&Parsed, Address.c_str()) == 0)
				{
					char Canonical[NETADDR_MAXSTRSIZE];
					net_addr_str(&Parsed, Canonical, sizeof(Canonical), true);
					if(std::none_of(m_Recent.begin(), m_Recent.end(), [&](const auto &Item) { return Item.first == Canonical; }))
					{
						m_Recent.emplace_back(Canonical, Field(Recent[I], "name"));
						m_Seven[Canonical] = Number(Recent[I], "seven") == 1;
					}
				}
			}
			const auto &Tags = (*Root)["tags"];
			for(int I = 0; Tags.type == json_array && I < int(Tags.u.array.length) && I < 256; ++I)
			{
				auto Address = Field(Tags[I], "address");
				const int Tag = Number(Tags[I], "tag");
				if(!Address.empty() && Address.size() < sizeof(CServerInfo::m_aAddress) && Tag >= 0 && Tag < 3)
					m_Tags.emplace(Address, Tag);
			}
		}
		void Save(IStorage *pStorage) const
		{
			CJsonStringWriter W;
			W.BeginObject();
			auto Int = [&](const char *pKey, int N) {W.WriteAttribute(pKey);W.WriteIntValue(N); };
			auto String = [&](const char *pKey, const std::string &S) {W.WriteAttribute(pKey);W.WriteStrValue(S.c_str()); };
			Int("ero", g_EroBrowserStyle);
			Int("hide", m_Hide);
			Int("notify", m_Notify);
			Int("good", m_Good);
			Int("medium", m_Medium);
			String("category", g_EroBrowserCategory);
			String("preset", m_aPresets[0]);
			String("preset2", m_aPresets[1]);
			String("preset3", m_aPresets[2]);
			Int("presetSlot", m_PresetSlot);
			W.WriteAttribute("recent");
			W.BeginArray();
			for(const auto &[Address, Name] : m_Recent)
			{
				W.BeginObject();
				String("address", Address);
				String("name", Name);
				Int("seven", m_Seven.count(Address) && m_Seven.at(Address));
				W.EndObject();
			}
			W.EndArray();
			W.WriteAttribute("tags");
			W.BeginArray();
			for(const auto &[Address, Tag] : m_Tags)
			{
				W.BeginObject();
				String("address", Address);
				Int("tag", Tag);
				W.EndObject();
			}
			W.EndArray();
			W.EndObject();
			EroMarketAssets::Store(pStorage, STATE_PATH, W.GetOutputString());
		}
		void Observe(IServerBrowser *pBrowser, IFavorites *pFavorites)
		{
			if(!m_Notify || time_get_nanoseconds() - m_Checked < std::chrono::seconds(2))
				return;
			m_Checked = time_get_nanoseconds();
			const IFavorites::CEntry *pEntries;
			int Count;
			pFavorites->AllEntries(&pEntries, &Count);
			std::map<std::string, int, std::less<>> Current;
			for(int I = 0; I < Count; ++I)
				for(int J = 0; J < pEntries[I].m_NumAddrs; ++J)
				{
					auto *pEntry = pBrowser->Find(pEntries[I].m_aAddrs[J]);
					if(!pEntry || pEntry->m_Info.m_MaxClients <= 0)
						continue;
					const auto &Info = pEntry->m_Info;
					const int Status = (Info.m_NumClients >= Info.m_MaxClients ? 1 : 0) | ((Info.m_Flags & SERVER_FLAG_PASSWORD) ? 2 : 0) | (Info.m_RequiresLogin ? 4 : 0);
					auto Previous = m_LastStatus.find(Info.m_aAddress);
					if(Previous != m_LastStatus.end())
					{
						const int Old = Previous->second;
						const bool Free = (Old & 1) && !(Status & 1);
						if(Free || ((Old ^ Status) & 6))
						{
							m_Notice = std::string(Localize(Free ? "Slots available" : "Server status changed")) + " · " + Info.m_aName;
							m_NoticeEnd = m_Checked + std::chrono::seconds(9);
						}
					}
					Current.emplace(Info.m_aAddress, Status);
					break;
				}
			m_LastStatus.swap(Current);
		}
	};
	CBrowserPreferences BrowserPrefs;

	void BrowserPreset(bool Save, IServerBrowser *pBrowser)
	{
		using namespace EroMarketAssets;
		CJsonStringWriter W;
		Json Root(JsonParse(BrowserPrefs.m_aPresets[BrowserPrefs.m_PresetSlot].data(), BrowserPrefs.m_aPresets[BrowserPrefs.m_PresetSlot].size()), json_value_free);
		if(!Save && !Root)
			return;
		if(Save)
			W.BeginObject();
		auto String = [&](const char *pName, auto &Value) {
			if(Save)
			{
				W.WriteAttribute(pName);
				W.WriteStrValue(Value);
			}
			else
				str_copy(Value, Field(*Root, pName).c_str());
		};
		auto Int = [&](const char *pName, int &Value) {
			if(Save)
			{
				W.WriteAttribute(pName);
				W.WriteIntValue(Value);
			}
			else
				Value = int((*Root)[pName]);
		};
#define FILTER_STRING(Name) String(#Name, g_Config.m_##Name);
#define FILTER_INT(Name) Int(#Name, g_Config.m_##Name);
		FILTER_STRING(BrFilterString)
		FILTER_STRING(BrExcludeString)
		FILTER_STRING(BrFilterGametype) FILTER_STRING(BrFilterServerAddress)
			FILTER_INT(BrFilterFull) FILTER_INT(BrFilterEmpty) FILTER_INT(BrFilterSpectators) FILTER_INT(BrFilterFriends)
				FILTER_INT(BrFilterCountry) FILTER_INT(BrFilterCountryIndex) FILTER_INT(BrFilterPw) FILTER_INT(BrFilterGametypeStrict)
					FILTER_INT(BrFilterConnectingPlayers) FILTER_INT(BrFilterUnfinishedMap) FILTER_INT(BrFilterLogin)
#undef FILTER_STRING
#undef FILTER_INT
						auto List = [&](const char *pKey, IFilterList &Filter, const auto &Items, const auto &Name) {
							if(Save)
							{
								W.WriteAttribute(pKey);
								W.BeginArray();
								for(const auto &Item : Items)
								{
									const char *pValue = Name(Item);
									if(Filter.Filtered(pValue))
										W.WriteStrValue(pValue);
								}
								W.EndArray();
							}
							else
							{
								Filter.Clear();
								const auto &Entries = (*Root)[pKey];
								if(Entries.type != json_array)
									return;
								for(unsigned I = 0; I < std::min(Entries.u.array.length, 256u); ++I)
								{
									const auto &Entry = Entries[int(I)];
									if(Entry.type == json_string && Entry.u.string.length < 64)
										Filter.Add((const char *)Entry);
								}
							}
						};
		List("communities", pBrowser->CommunitiesFilter(), pBrowser->Communities(), [](const auto &Item) { return Item.Id(); });
		List("countries", pBrowser->CountriesFilter(), pBrowser->CommunityCache().SelectableCountries(), [](const auto *pItem) { return pItem->Name(); });
		List("types", pBrowser->TypesFilter(), pBrowser->CommunityCache().SelectableTypes(), [](const auto *pItem) { return pItem->Name(); });
		if(Save)
		{
			W.WriteAttribute("category");
			W.WriteStrValue(g_EroBrowserCategory.c_str());
			W.EndObject();
			BrowserPrefs.m_aPresets[BrowserPrefs.m_PresetSlot] = W.GetOutputString();
		}
		else
		{
			g_EroBrowserCategory = Field(*Root, "category").substr(0, 63);
			g_Config.m_BrFilterCountryIndex = std::clamp(g_Config.m_BrFilterCountryIndex, int(CountryCode::MINIMUM), int(CountryCode::MAXIMUM));
		}
	}
} // namespace

void EroBrowserRememberServer(IClient *pClient, IStorage *pStorage)
{
	// The server description can arrive after the initial snapshot.
	if(pClient->State() != IClient::STATE_ONLINE)
	{
		const char *Name = pClient->ServerInfo().m_aName;
		if(*Name && !BrowserPrefs.m_Recent.empty() && BrowserPrefs.m_Recent.front().second != Name)
		{
			BrowserPrefs.m_Recent.front().second = Name;
			BrowserPrefs.Save(pStorage);
		}
		return;
	}
	char aAddress[NETADDR_MAXSTRSIZE];
	net_addr_str(&pClient->ServerAddress(), aAddress, sizeof(aAddress), true);
	NETADDR Parsed;
	if(net_addr_from_str(&Parsed, aAddress) != 0)
		return;
	BrowserPrefs.Load(pStorage);
	auto &Recent = BrowserPrefs.m_Recent;
	const auto &Info = pClient->ServerInfo();
	std::string Name = Info.m_aName;
	auto It = std::find_if(Recent.begin(), Recent.end(), [&](const auto &Item) { return Item.first == aAddress; });
	if(It != Recent.end())
	{
		if(Name.empty())
			Name = It->second;
		Recent.erase(It);
	}
	Recent.insert(Recent.begin(), {aAddress, Name.empty() ? aAddress : Name});
	BrowserPrefs.m_Seven[aAddress] = pClient->IsSixup();
	if(Recent.size() > 10)
	{
		BrowserPrefs.m_Seven.erase(Recent.back().first);
		Recent.pop_back();
	}
	BrowserPrefs.Save(pStorage);
}

static constexpr ColorRGBA HIGHLIGHTED_TEXT_COLOR = ColorRGBA(0.4f, 0.4f, 1.0f, 1.0f);

static ColorRGBA PlayerBackgroundColor(bool Friend, bool Clan, bool Afk, bool InSelectedServer, bool Inside)
{
	const auto Tint = Friend ? ColorRGBA(0x82bc9bu) : Clan ? ColorRGBA(0x999fcau) : s_BrowserTheme.m_Text;
	return EroThemes::Blend(s_BrowserTheme.m_Panel, InSelectedServer ? s_BrowserTheme.m_Accent : Tint,
		(InSelectedServer ? .20f : Afk ? .025f : .06f) + (Inside ? .06f : 0.f));
}

template<size_t N>
static void FormatServerbrowserPing(char (&aBuffer)[N], const CServerInfo *pInfo)
{
	if(!pInfo->m_LatencyIsEstimated)
	{
		str_format(aBuffer, sizeof(aBuffer), "%d", pInfo->m_Latency);
		return;
	}
	static const char *const LOCATION_NAMES[CServerInfo::NUM_LOCS] = {
		"", // LOC_UNKNOWN
		Localizable("AFR"), // LOC_AFRICA
		Localizable("ASI"), // LOC_ASIA
		Localizable("AUS"), // LOC_AUSTRALIA
		Localizable("EUR"), // LOC_EUROPE
		Localizable("NA"), // LOC_NORTH_AMERICA
		Localizable("SA"), // LOC_SOUTH_AMERICA
		Localizable("CHN"), // LOC_CHINA
	};
	dbg_assert(0 <= pInfo->m_Location && pInfo->m_Location < CServerInfo::NUM_LOCS, "location out of range");
	str_copy(aBuffer, Localize(LOCATION_NAMES[pInfo->m_Location]));
}

static ColorRGBA GetPingTextColor(int Latency)
{
	return color_cast<ColorRGBA>(ColorHSLA((300.0f - std::clamp(Latency, 0, 300)) / 1000.0f, 1.0f, 0.5f));
}

static ColorRGBA BrowserPing(const CServerInfo &Server)
{
	const ColorRGBA Neutral(0xbdbdc5u);
	if(Server.m_LatencyIsEstimated || Server.m_Latency < 0 || Server.m_Latency >= 999)
		return Neutral;
	if(!g_EroBrowserStyle)
		return g_Config.m_UiColorizePing ? EroThemes::Blend(Neutral, GetPingTextColor(Server.m_Latency), .22f) : Neutral;
	const int Quality = Server.m_Latency <= BrowserPrefs.m_Good ? 0 : Server.m_Latency <= BrowserPrefs.m_Medium ? 1 : 2;
	return EroThemes::Blend(Neutral, MONITOR_COLORS[Quality], .63f);
}

namespace
{
	struct CPreview
	{
		std::string m_Map;
		IGraphics::CTextureHandle m_Texture;
		int64_t m_LastUse = 0;
	};
	struct CMapPreviewCache
	{
		CPreview m_aEntries[8];
		std::string m_Map;
		int64_t m_Start = 0;
		bool m_Expanded = false;
		std::shared_ptr<IHttpRequest> m_Request;
		std::shared_ptr<EroMarketAssets::CAssetValidation> m_Job;

		void Cancel()
		{
			if(m_Request)
				m_Request->Abort();
			if(m_Job)
				m_Job->Abort();
			m_Request.reset();
			m_Job.reset();
		}

		CPreview *Lookup(CGameClient *G, IHttp *Http, const char *pMap)
		{
			using namespace EroMarketAssets;
			const auto Now = time_get();
			if(m_Map != pMap)
			{
				Cancel();
				m_Map = pMap;
				m_Expanded = false;
				m_Start = Now + time_freq() / 4;
			}
			if(m_Map.empty())
				return nullptr;
			auto *pSlot = m_aEntries;
			for(auto &Entry : m_aEntries)
			{
				if(Entry.m_Map == m_Map)
				{
					if(Entry.m_Texture.IsValid())
					{
						Entry.m_LastUse = Now;
						return &Entry;
					}
					if(Now - Entry.m_LastUse < 60 * time_freq())
						return nullptr;
					pSlot = &Entry;
					break;
				}
				if(Entry.m_LastUse < pSlot->m_LastUse)
					pSlot = &Entry;
			}
			if(Now < m_Start)
				return nullptr;
			if(!m_Request && !m_Job)
			{
				std::string File = m_Map;
				std::replace(File.begin(), File.end(), ' ', '_');
				char aEscaped[512];
				EscapeUrl(aEscaped, File.c_str());
				m_Request = CTeeDataProvider::Fetch(Http, std::string("https://ddnet.org/ranks/maps/") + aEscaped + ".png", 1024 * 1024);
				return nullptr;
			}
			if(m_Request)
			{
				if(!m_Request->Done())
					return nullptr;
				if(m_Request->State() == EHttpState::DONE && m_Request->StatusCode() == 200)
				{
					unsigned char *P;
					size_t N;
					m_Request->Result(&P, &N);
					CAsset A;
					A.m_Kind = MAPART;
					A.m_Width = 8;
					A.m_Height = 5;
					if(N)
					{
						m_Job = std::make_shared<CAssetValidation>(A, std::string((char *)P, N), true, nullptr, true);
						G->Engine()->AddJob(m_Job);
					}
				}
				m_Request.reset();
			}
			if(m_Job && !m_Job->Done())
				return nullptr;
			if(pSlot->m_Texture.IsValid())
				G->Graphics()->UnloadTexture(&pSlot->m_Texture);
			pSlot->m_Map = m_Map;
			pSlot->m_LastUse = Now;
			if(m_Job && m_Job->m_Valid)
			{
				ConvertToRgba(m_Job->m_Image);
				pSlot->m_Texture = G->Graphics()->LoadTextureRawMove(m_Job->m_Image, 0, "DDNet map preview");
			}
			m_Job.reset();
			return pSlot->m_Texture.IsValid() ? pSlot : nullptr;
		}
	} s_Previews;
}

void CMenus::ClearMapPreviews()
{
	s_Previews.Cancel();
	for(auto &Entry : s_Previews.m_aEntries)
		if(Entry.m_Texture.IsValid())
			Graphics()->UnloadTexture(&Entry.m_Texture);
	s_Previews = {};
}

void CMenus::RenderServerbrowserServerList(CUIRect View, bool &WasListboxItemActivated)
{
	static CListBox s_ListBox;
	static const auto ScrollStyle = EroBrowserStyle::ScrollStyle();
	s_ListBox.SetScrollbarWidth(ScrollStyle.m_ScrollbarThickness);
	s_ListBox.SetScrollbarMargin(ScrollStyle.m_ScrollbarMargin);

	CUIRect Toggle;
	View.HSplitTop(21, &Toggle, &View);
	Toggle.VSplitLeft(168, &Toggle, nullptr);
	if(DoButton_CheckBox(&g_Config.m_EroGroupMaps, Localize("Group by map"), g_Config.m_EroGroupMaps, &Toggle))
		g_Config.m_EroGroupMaps ^= 1;
	CUIRect Headers;
	View.HSplitTop(ms_ListheaderHeight, &Headers, &View);
	Headers.Draw(s_BrowserCard, IGraphics::CORNER_T, 5.0f);
	Headers.VSplitRight(s_ListBox.ScrollbarWidthMax(), &Headers, nullptr);
	View.Draw(s_BrowserTheme.m_Panel, IGraphics::CORNER_NONE, 0.0f);

	struct SColumn
	{
		int m_Id;
		int m_Sort;
		const char *m_pCaption;
		int m_Direction;
		float m_Width;
		CUIRect m_Rect;
	};

	enum
	{
		COL_FLAG_LOCK = 0,
		COL_FLAG_FAV,
		COL_NAME,
		COL_GAMETYPE,
		COL_MAP,
		COL_FRIENDS,
		COL_PLAYERS,
		COL_PING,
	};

	enum
	{
		UI_ELEM_LOCK_ICON = 0,
		UI_ELEM_FAVORITE_ICON,
		UI_ELEM_NAME_1,
		UI_ELEM_NAME_2,
		UI_ELEM_NAME_3,
		UI_ELEM_GAMETYPE,
		UI_ELEM_MAP_1,
		UI_ELEM_MAP_2,
		UI_ELEM_MAP_3,
		UI_ELEM_FINISH_ICON,
		UI_ELEM_PLAYERS,
		UI_ELEM_FRIEND_ICON,
		UI_ELEM_PING,
		UI_ELEM_KEY_ICON,
		NUM_UI_ELEMS,
	};

	constexpr float ClickableIconSpace = 20.0f;

	static SColumn s_aCols[] = {
		{-1, -1, "", -1, 2.0f, {0}},
		{COL_FLAG_LOCK, -1, "", -1, 14.0f, {0}},
		{COL_FLAG_FAV, IServerBrowser::SORT_FAVORITES, "", -1, ClickableIconSpace, {0}},
		{COL_NAME, IServerBrowser::SORT_NAME, Localizable("Name"), 0, 50.0f, {0}},
		{COL_GAMETYPE, IServerBrowser::SORT_GAMETYPE, Localizable("Type"), 1, 50.0f, {0}},
		{COL_MAP, IServerBrowser::SORT_MAP, Localizable("Map"), 1, 100.f, {0}},
		{COL_FRIENDS, IServerBrowser::SORT_NUMFRIENDS, "", 1, ClickableIconSpace, {0}},
		{COL_PLAYERS, IServerBrowser::SORT_NUMPLAYERS, Localizable("Players"), 1, 60.0f, {0}},
		{-1, -1, "", 1, 4.0f, {0}},
		{COL_PING, IServerBrowser::SORT_PING, Localizable("Ping"), 1, 40.0f, {0}},
	};

	const int NumCols = std::size(s_aCols);

	// Column IDs must remain stable for sorting, widths must follow the viewport.
	for(auto &Col : s_aCols)
	{
		if(Col.m_Id == COL_MAP)
			Col.m_Width = std::clamp(Headers.w * .20f, 65.f, 200.f);
		if(Col.m_Id == COL_GAMETYPE)
			Col.m_Width = std::clamp(Headers.w * .085f, 43.f, 85.f);
	}
	// do layout
	for(int i = 0; i < NumCols; i++)
	{
		if(s_aCols[i].m_Direction == -1)
		{
			Headers.VSplitLeft(s_aCols[i].m_Width, &s_aCols[i].m_Rect, &Headers);

			if(i + 1 < NumCols)
			{
				Headers.VSplitLeft(2.0f, nullptr, &Headers);
			}
		}
	}

	for(int i = NumCols - 1; i >= 0; i--)
	{
		if(s_aCols[i].m_Direction == 1)
		{
			Headers.VSplitRight(s_aCols[i].m_Width, &Headers, &s_aCols[i].m_Rect);
			Headers.VSplitRight(2.0f, &Headers, nullptr);
		}
	}

	for(auto &Col : s_aCols)
	{
		if(Col.m_Direction == 0)
			Col.m_Rect = Headers;
	}

	const bool PlayersOrPing = (g_Config.m_BrSort == IServerBrowser::SORT_NUMPLAYERS || g_Config.m_BrSort == IServerBrowser::SORT_PING);

	// do headers
	for(const auto &Col : s_aCols)
	{
		int Checked = g_Config.m_BrSort == Col.m_Sort;
		if(PlayersOrPing && g_Config.m_BrSortOrder == 2 && (Col.m_Sort == IServerBrowser::SORT_NUMPLAYERS || Col.m_Sort == IServerBrowser::SORT_PING))
			Checked = 2;

		if(g_EroBrowserStyle && Checked)
			Col.m_Rect.Draw(s_BrowserTheme.m_Text.WithAlpha(.08f), IGraphics::CORNER_ALL, 3);
		if(DoButton_GridHeader(&Col.m_Id, Localize(Col.m_pCaption), g_EroBrowserStyle ? 0 : Checked, &Col.m_Rect))
		{
			if(Col.m_Sort != -1)
			{
				if(g_Config.m_BrSort == Col.m_Sort)
					g_Config.m_BrSortOrder = (g_Config.m_BrSortOrder + 1) % (PlayersOrPing ? 3 : 2);
				else
					g_Config.m_BrSortOrder = 0;
				g_Config.m_BrSort = Col.m_Sort;
			}
		}

		if(Col.m_Id == COL_FRIENDS)
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
			Ui()->DoLabel(&Col.m_Rect, FontIcon::HEART, 14.0f, TEXTALIGN_MC);
			TextRender()->SetRenderFlags(0);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
		else if(Col.m_Id == COL_FLAG_FAV)
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
			Ui()->DoLabel(&Col.m_Rect, FontIcon::STAR, 14.0f, TEXTALIGN_MC);
			TextRender()->SetRenderFlags(0);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
	}

	const int NumServers = ServerBrowser()->NumSortedServers();

	// display important messages in the middle of the screen so no
	// users misses it
	{
		if(!ServerBrowser()->NumServers() && ServerBrowser()->IsGettingServerlist())
		{
			Ui()->DoLabel(&View, Localize("Getting server list from master server"), 16.0f, TEXTALIGN_MC);
		}
		else if(!ServerBrowser()->NumServers())
		{
			if(ServerBrowser()->GetCurrentType() == IServerBrowser::TYPE_LAN)
			{
				CUIRect Label, Button;
				View.HMargin((View.h - (16.0f + 18.0f + 8.0f)) / 2.0f, &Label);
				Label.HSplitTop(16.0f, &Label, &Button);
				Button.HSplitTop(8.0f, nullptr, &Button);
				Button.VMargin((Button.w - 320.0f) / 2.0f, &Button);
				char aBuf[128];
				str_format(aBuf, sizeof(aBuf), Localize("No local servers found (ports %d-%d)"), IServerBrowser::LAN_PORT_BEGIN, IServerBrowser::LAN_PORT_END);
				Ui()->DoLabel(&Label, aBuf, 16.0f, TEXTALIGN_MC);
				static CButtonContainer s_StartLocalServerButton;
				if(DoButton_Menu(&s_StartLocalServerButton, Localize("Start and connect to local server"), 0, &Button))
				{
					if(GameClient()->m_LocalServer.IsServerRunning())
					{
						RefreshBrowserTab(true);
						Connect("localhost");
					}
					else if(GameClient()->m_LocalServer.RunServer({}))
					{
						Connect("localhost");
					}
				}
			}
			else if(ServerBrowser()->IsServerlistError())
			{
				Ui()->DoLabel(&View, Localize("Could not get server list from master server"), 16.0f, TEXTALIGN_MC);
			}
			else
			{
				Ui()->DoLabel(&View, Localize("No servers found"), 16.0f, TEXTALIGN_MC);
			}
		}
		else if(ServerBrowser()->NumServers() && !NumServers)
		{
			Ui()->DoLabel(&View, Localize("No servers match your filter criteria"), 15, TEXTALIGN_MC);
		}
	}

	s_ListBox.SetActive(!Ui()->IsPopupOpen());
	struct CGroup
	{
		bool m_Open = false;
		std::vector<int> m_vIndices;
	};
	static std::map<std::string, CGroup, std::less<>> s_Groups;
	static std::vector<decltype(s_Groups)::iterator> s_vOrder;
	static std::vector<int> s_vRows;
	const bool Grouped = g_Config.m_EroGroupMaps != 0;
	if(Grouped)
	{
		for(auto Group : s_vOrder)
			Group->second.m_vIndices.clear();
		s_vOrder.clear();
		s_vRows.clear();
		for(int i = 0; i < NumServers; ++i)
		{
			const char *pMap = ServerBrowser()->SortedGet(i)->m_aMap;
			auto It = s_Groups.find(pMap);
			if(It == s_Groups.end())
				It = s_Groups.try_emplace(pMap).first;
			auto &Indices = It->second.m_vIndices;
			if(Indices.empty())
				s_vOrder.push_back(It);
			Indices.push_back(i);
		}
		for(auto It = s_Groups.begin(); It != s_Groups.end();)
			if(It->second.m_vIndices.empty())
				It = s_Groups.erase(It);
			else
				++It;
		int Index = 0;
		for(auto It : s_vOrder)
		{
			s_vRows.push_back(-1 - Index++);
			const auto &Group = It->second;
			if(Group.m_Open)
				s_vRows.insert(s_vRows.end(), Group.m_vIndices.begin(), Group.m_vIndices.end());
		}
	}
	const int NumRows = Grouped ? (int)s_vRows.size() : NumServers;
	s_ListBox.DoStart(ms_ListheaderHeight, NumRows, 1, 3, -1, &View, false, IGraphics::CORNER_ALL, false, &ScrollStyle);

	if(m_ServerBrowserShouldRevealSelection)
	{
		s_ListBox.ScrollToSelected();
		m_ServerBrowserShouldRevealSelection = false;
	}
	m_SelectedIndex = -1;

	const auto &&RenderBrowserIcons = [this](CUIElement::SUIElementRect &UIRect, CUIRect *pRect, const ColorRGBA &TextColor, const ColorRGBA &TextOutlineColor, const char *pText, int TextAlign, bool SmallFont = false) {
		const float FontSize = SmallFont ? 6.0f : 14.0f;
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
		TextRender()->TextColor(TextColor);
		TextRender()->TextOutlineColor(TextOutlineColor);
		Ui()->DoLabelStreamed(UIRect, pRect, pText, FontSize, TextAlign);
		TextRender()->TextOutlineColor(0, 0, 0, 0);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	};

	std::vector<CUIElement *> &vpServerBrowserUiElements = m_avpServerBrowserUiElements[ServerBrowser()->GetCurrentType()];
	if(vpServerBrowserUiElements.size() < (size_t)NumServers)
		vpServerBrowserUiElements.resize(NumServers, nullptr);

	for(int RowIndex = 0; RowIndex < NumRows; ++RowIndex)
	{
		const int i = Grouped ? s_vRows[RowIndex] : RowIndex;
		if(i < 0)
		{
			auto &[Map, Group] = *s_vOrder[-1 - i];
			const auto Header = s_ListBox.DoNextItem(&Group, false);
			if(Header.m_Visible)
			{
				CUIRect R = Header.m_Rect;
				R.Margin(1, &R);
				R.Draw(Ui()->MouseHovered(&R) ? s_BrowserCard : s_BrowserTheme.m_Panel, IGraphics::CORNER_ALL, 4);
				R.VMargin(6, &R);
				int Players = 0, Ping = -1;
				for(int Server : Group.m_vIndices)
				{
					const auto *p = ServerBrowser()->SortedGet(Server);
					Players += ServerBrowser()->Players(*p);
					if(!p->m_LatencyIsEstimated && (Ping < 0 || p->m_Latency < Ping))
						Ping = p->m_Latency;
				}
				CUIRect Stats;
				R.VSplitRight(145, &R, &Stats);
				char aText[256];
				str_format(aText, sizeof(aText), "%s  %s  (%d)", Group.m_Open ? "−" : "+", Map.c_str(), (int)Group.m_vIndices.size());
				SLabelProperties Props;
				Props.m_MaxWidth = R.w;
				Props.m_EllipsisAtEnd = true;
				Ui()->DoLabel(&R, aText, 12, TEXTALIGN_ML, Props);
				str_format(aText, sizeof(aText), "%s %d   ·   %s", Localize("Players"), Players, Ping < 0 ? "—" : (std::to_string(Ping) + " ms").c_str());
				Ui()->DoLabel(&Stats, aText, 11, TEXTALIGN_MR);
			}
			continue;
		}
		const CServerInfo *pItem = ServerBrowser()->SortedGet(i);

		const CListboxItem ListItem = s_ListBox.DoNextItem(pItem, str_comp(pItem->m_aAddress, g_Config.m_UiServerAddress) == 0);
		if(ListItem.m_Selected)
			m_SelectedIndex = i;

		if(!ListItem.m_Visible)
		{
			// reset active item, if not visible
			if(Ui()->CheckActiveItem(pItem))
				Ui()->SetActiveItem(nullptr);

			// don't render invisible items
			continue;
		}

		if(vpServerBrowserUiElements[i] == nullptr)
		{
			vpServerBrowserUiElements[i] = Ui()->GetNewUIElement(NUM_UI_ELEMS);
		}
		CUIElement *pUiElement = vpServerBrowserUiElements[i];

		{
			CUIRect Row = ListItem.m_Rect;
			if(ListItem.m_Selected)
			{
				Row.Draw(EroThemes::Blend(s_BrowserTheme.m_Panel, s_BrowserTheme.m_Accent, .24f), 0, 0);
				CUIRect{Row.x, Row.y, 3, Row.h}.Draw(s_BrowserTheme.m_Accent, 0, 0);
			}
			else if(Ui()->MouseHovered(&Row))
				Row.Draw(s_BrowserCard, 0, 0);
			CUIRect{Row.x, Row.y + Row.h - .5f, Row.w, .5f}.Draw(s_BrowserTheme.m_Text.WithAlpha(.075f), 0, 0);
		}

		const float FontSize = 11.5f;
		char aTemp[64];
		for(const auto &Col : s_aCols)
		{
			CUIRect Button;
			Button.x = Col.m_Rect.x;
			Button.y = ListItem.m_Rect.y;
			Button.h = ListItem.m_Rect.h;
			Button.w = Col.m_Rect.w;

			const int Id = Col.m_Id;
			if(Id == COL_FLAG_LOCK)
			{
				if(pItem->m_Flags & SERVER_FLAG_PASSWORD)
				{
					RenderBrowserIcons(*pUiElement->Rect(UI_ELEM_LOCK_ICON), &Button, ColorRGBA(0.75f, 0.75f, 0.75f, 1.0f), TextRender()->DefaultTextOutlineColor(), FontIcon::LOCK, TEXTALIGN_MC);
				}
				else if(pItem->m_RequiresLogin)
				{
					RenderBrowserIcons(*pUiElement->Rect(UI_ELEM_KEY_ICON), &Button, ColorRGBA(0.75f, 0.75f, 0.75f, 1.0f), TextRender()->DefaultTextOutlineColor(), FontIcon::KEY, TEXTALIGN_MC);
				}
			}
			else if(Id == COL_FLAG_FAV)
			{
				if(pItem->m_Favorite != TRISTATE::NONE)
				{
					const auto Tag = BrowserPrefs.m_Tags.find(pItem->m_aAddress);
					const auto Color = g_EroBrowserStyle && Tag != BrowserPrefs.m_Tags.end() ? s_aTagColors[Tag->second] : ColorRGBA(1.0f, 0.85f, 0.3f, 1);
					RenderBrowserIcons(*pUiElement->Rect(UI_ELEM_FAVORITE_ICON), &Button, Color, TextRender()->DefaultTextOutlineColor(), FontIcon::STAR, TEXTALIGN_MC);
				}
			}
			else if(Id == COL_NAME)
			{
				SLabelProperties Props;
				Props.m_MaxWidth = Button.w;
				Props.m_StopAtEnd = true;
				Props.m_EnableWidthCheck = false;
				bool Printed = false;
				if(EroConnect::Query()[0] && (pItem->m_QuickSearchHit & IServerBrowser::QUICK_SERVERNAME))
					Printed = PrintHighlighted(pItem->m_aName, [&](const char *pFilteredStr, const int FilterLen) {
						Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_NAME_1), &Button, pItem->m_aName, FontSize, TEXTALIGN_ML, Props, (int)(pFilteredStr - pItem->m_aName));
						TextRender()->TextColor(HIGHLIGHTED_TEXT_COLOR);
						Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_NAME_2), &Button, pFilteredStr, FontSize, TEXTALIGN_ML, Props, FilterLen, &pUiElement->Rect(UI_ELEM_NAME_1)->m_Cursor);
						TextRender()->TextColor(TextRender()->DefaultTextColor());
						Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_NAME_3), &Button, pFilteredStr + FilterLen, FontSize, TEXTALIGN_ML, Props, -1, &pUiElement->Rect(UI_ELEM_NAME_2)->m_Cursor);
					});
				if(!Printed)
					Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_NAME_1), &Button, pItem->m_aName, FontSize, TEXTALIGN_ML, Props);
			}
			else if(Id == COL_GAMETYPE)
			{
				SLabelProperties Props;
				Props.m_MaxWidth = Button.w;
				Props.m_StopAtEnd = true;
				Props.m_EnableWidthCheck = false;
				if(g_Config.m_UiColorizeGametype)
				{
					TextRender()->TextColor(EroThemes::Blend(ColorRGBA(0xbdbdc5u), pItem->m_GametypeColor, .12f));
				}
				Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_GAMETYPE), &Button, pItem->m_aGameType, FontSize, TEXTALIGN_ML, Props);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
			}
			else if(Id == COL_MAP)
			{
				{
					CUIRect Icon;
					Button.VMargin(4.0f, &Button);
					Button.VSplitLeft(Button.h, &Icon, &Button);
					if(g_Config.m_BrIndicateFinished && pItem->m_HasRank == CServerInfo::RANK_RANKED)
					{
						Icon.Margin(2.0f, &Icon);
						RenderBrowserIcons(*pUiElement->Rect(UI_ELEM_FINISH_ICON), &Icon, TextRender()->DefaultTextColor(), TextRender()->DefaultTextOutlineColor(), FontIcon::FLAG_CHECKERED, TEXTALIGN_MC);
					}
				}

				SLabelProperties Props;
				Props.m_MaxWidth = Button.w;
				Props.m_StopAtEnd = true;
				Props.m_EnableWidthCheck = false;
				bool Printed = false;
				if(EroConnect::Query()[0] && (pItem->m_QuickSearchHit & IServerBrowser::QUICK_MAPNAME))
					Printed = PrintHighlighted(pItem->m_aMap, [&](const char *pFilteredStr, const int FilterLen) {
						Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_MAP_1), &Button, pItem->m_aMap, FontSize, TEXTALIGN_ML, Props, (int)(pFilteredStr - pItem->m_aMap));
						TextRender()->TextColor(HIGHLIGHTED_TEXT_COLOR);
						Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_MAP_2), &Button, pFilteredStr, FontSize, TEXTALIGN_ML, Props, FilterLen, &pUiElement->Rect(UI_ELEM_MAP_1)->m_Cursor);
						TextRender()->TextColor(TextRender()->DefaultTextColor());
						Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_MAP_3), &Button, pFilteredStr + FilterLen, FontSize, TEXTALIGN_ML, Props, -1, &pUiElement->Rect(UI_ELEM_MAP_2)->m_Cursor);
					});
				if(!Printed)
					Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_MAP_1), &Button, pItem->m_aMap, FontSize, TEXTALIGN_ML, Props);
			}
			else if(Id == COL_FRIENDS)
			{
				if(pItem->m_FriendState != IFriends::FRIEND_NO)
				{
					RenderBrowserIcons(*pUiElement->Rect(UI_ELEM_FRIEND_ICON), &Button, ColorRGBA(0.94f, 0.4f, 0.4f, 1.0f), TextRender()->DefaultTextOutlineColor(), FontIcon::HEART, TEXTALIGN_MC);

					if(pItem->m_FriendNum > 1)
					{
						str_format(aTemp, sizeof(aTemp), "%d", pItem->m_FriendNum);
						TextRender()->TextColor(0.94f, 0.8f, 0.8f, 1.0f);
						Ui()->DoLabel(&Button, aTemp, 9.0f, TEXTALIGN_MC);
						TextRender()->TextColor(TextRender()->DefaultTextColor());
					}
				}
			}
			else if(Id == COL_PLAYERS)
			{
				str_format(aTemp, sizeof(aTemp), "%i/%i", pItem->m_NumFilteredPlayers, ServerBrowser()->Max(*pItem));
				if(EroConnect::Query()[0] && (pItem->m_QuickSearchHit & IServerBrowser::QUICK_PLAYER))
				{
					TextRender()->TextColor(HIGHLIGHTED_TEXT_COLOR);
				}
				Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_PLAYERS), &Button, aTemp, FontSize, TEXTALIGN_MR);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
			}
			else if(Id == COL_PING)
			{
				Button.VMargin(4.0f, &Button);
				FormatServerbrowserPing(aTemp, pItem);
				TextRender()->TextColor(BrowserPing(*pItem));
				Ui()->DoLabelStreamed(*pUiElement->Rect(UI_ELEM_PING), &Button, aTemp, FontSize, TEXTALIGN_MR);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
			}
		}
	}

	const int SelectedRow = s_ListBox.DoEnd();
	const int NewSelected = Grouped && SelectedRow >= 0 && SelectedRow < NumRows ? s_vRows[SelectedRow] : SelectedRow;
	if(Grouped && SelectedRow >= 0 && NewSelected < 0)
	{
		auto &Group = s_vOrder[-1 - NewSelected]->second;
		Group.m_Open = !Group.m_Open;
		WasListboxItemActivated = false;
		return;
	}
	if(NewSelected != m_SelectedIndex)
	{
		m_SelectedIndex = NewSelected;
		if(m_SelectedIndex >= 0)
		{
			// select the new server
			const CServerInfo *pItem = ServerBrowser()->SortedGet(NewSelected);
			if(pItem)
			{
				str_copy(g_Config.m_UiServerAddress, pItem->m_aAddress);
				m_ServerBrowserShouldRevealSelection = true;
			}
		}
	}

	WasListboxItemActivated = s_ListBox.WasItemActivated();
}

void CMenus::RenderServerbrowserStatusBox(CUIRect StatusBox, bool WasListboxItemActivated)
{
	// Render bar that shows the loading progression.
	// The bar is only shown while loading and fades out when it's done.
	CUIRect RefreshBar;
	StatusBox.HSplitTop(5.0f, &RefreshBar, &StatusBox);
	static float s_LoadingProgressionFadeEnd = 0.0f;
	if(ServerBrowser()->IsRefreshing() && ServerBrowser()->LoadingProgression() < 100)
	{
		s_LoadingProgressionFadeEnd = Client()->GlobalTime() + 2.0f;
	}
	const float LoadingProgressionTimeDiff = s_LoadingProgressionFadeEnd - Client()->GlobalTime();
	if(LoadingProgressionTimeDiff > 0.0f)
	{
		const float RefreshBarAlpha = std::min(LoadingProgressionTimeDiff, 0.8f);
		RefreshBar.h = 2.0f;
		RefreshBar.w *= ServerBrowser()->LoadingProgression() / 100.0f;
		RefreshBar.Draw(s_BrowserTheme.m_Text.WithAlpha(RefreshBarAlpha), IGraphics::CORNER_NONE, 0.0f);
	}

	CUIRect ServersPlayersOnline, ServerAddr, ConnectButtons;
	StatusBox.Draw(s_BrowserTheme.m_Panel, IGraphics::CORNER_ALL, 5);
	StatusBox.Margin(4, &StatusBox);
	const float Side = (StatusBox.w - 234.f) * .5f;
	StatusBox.VSplitLeft(Side, &ServerAddr, &StatusBox);
	StatusBox.VSplitLeft(234, &ServersPlayersOnline, &ConnectButtons);
	ServerAddr.w = std::min(370.f, ServerAddr.w - 5);
	ConnectButtons.VSplitRight(196, nullptr, &ConnectButtons);
	{
		CUIRect ServersOnline, PlayersOnline;
		ServersPlayersOnline.VSplitRight(94, &ServersOnline, &PlayersOnline);
		char aBuf[128];
		if(ServerBrowser()->NumServers() != 1)
			str_format(aBuf, sizeof(aBuf), Localize("%d of %d servers"), ServerBrowser()->NumSortedServers(), ServerBrowser()->NumServers());
		else
			str_format(aBuf, sizeof(aBuf), Localize("%d of %d server"), ServerBrowser()->NumSortedServers(), ServerBrowser()->NumServers());
		Ui()->DoLabel(&ServersOnline, aBuf, 12.0f, TEXTALIGN_MC);

		const int NumPlayers = ServerBrowser()->NumSortedPlayers();

		if(NumPlayers != 1)
			str_format(aBuf, sizeof(aBuf), Localize("%d players"), NumPlayers);
		else
			str_format(aBuf, sizeof(aBuf), Localize("%d player"), NumPlayers);
		CUIRect Presence;
		PlayersOnline.HSplitMid(&PlayersOnline, &Presence);
		Ui()->DoLabel(&PlayersOnline, aBuf, 10, TEXTALIGN_MC);
		const int Total = EroPresence::Global();
		if(Total >= 0)
			str_format(aBuf, sizeof(aBuf), "Ero · %d", Total);
		else
			str_copy(aBuf, "Ero · —");
		Ui()->DoLabel(&Presence, aBuf, 10, TEXTALIGN_MC);
	}

	// address info
	{
		CUIRect ServerAddrLabel, ServerAddrEditBox;
		ServerAddr.Margin(2.0f, &ServerAddr);
		ServerAddr.VSplitLeft(ServerAddr.w < 280 ? 84.f : 103.f, &ServerAddrLabel, &ServerAddrEditBox);

		Ui()->DoLabel(&ServerAddrLabel, Localize("Server address:"), 12.f, TEXTALIGN_ML);
		static CLineInput s_ServerAddressInput(g_Config.m_UiServerAddress, sizeof(g_Config.m_UiServerAddress));
		if(EroBrowserStyle::Field(Ui(), &s_ServerAddressInput, ServerAddrEditBox, 12.0f, s_BrowserCard))
			m_ServerBrowserShouldRevealSelection = true;
	}

	CUIRect ButtonRefresh;
	ConnectButtons.VSplitLeft(35, &ButtonRefresh, &ConnectButtons);
	ConnectButtons.VSplitLeft(7, nullptr, &ConnectButtons);
	// refresh button
	{
		char aLabelBuf[32] = {0};
		const auto &&RefreshLabelFunc = [this, aLabelBuf]() mutable {
			if(ServerBrowser()->IsRefreshing() || ServerBrowser()->IsGettingServerlist())
				str_format(aLabelBuf, sizeof(aLabelBuf), "%s%s", FontIcon::ARROW_ROTATE_RIGHT, FontIcon::ELLIPSIS);
			else
				str_copy(aLabelBuf, FontIcon::ARROW_ROTATE_RIGHT);
			return aLabelBuf;
		};

		SMenuButtonProperties Props;
		Props.m_Color = s_BrowserCard;
		Props.m_HintRequiresStringCheck = true;
		Props.m_UseIconFont = true;

		static CButtonContainer s_RefreshButton;
		if(Ui()->DoButton_Menu(m_RefreshButton, &s_RefreshButton, RefreshLabelFunc, &ButtonRefresh, Props) || (!Ui()->IsPopupOpen() && (Input()->KeyPress(KEY_F5) || (Input()->KeyPress(KEY_R) && Input()->ModifierIsPressed()))))
		{
			RefreshBrowserTab(true);
		}
	}

	{
		CUIRect ButtonConnect = ConnectButtons;
		// connect button
		{
			const auto &&ConnectLabelFunc = []() { return Localize("Connect"); };

			SMenuButtonProperties Props;
			Props.m_Color = s_BrowserTheme.m_Accent.WithAlpha(.80f);

			static CButtonContainer s_ConnectButton;
			static float Press = 0;
			float Step = g_Config.m_EroTransitions ? std::min(1.f, Client()->RenderFrameTime() / .09f) : 1.f;
			Press += std::clamp((Ui()->ActiveItem() == &s_ConnectButton ? 1.f : 0.f) - Press, -Step, Step);
			ButtonConnect.Margin(Press, &ButtonConnect);
			if(Ui()->DoButton_Menu(m_ConnectButton, &s_ConnectButton, ConnectLabelFunc, &ButtonConnect, Props) || WasListboxItemActivated || (!Ui()->IsPopupOpen() && Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER)))
			{
				Connect(g_Config.m_UiServerAddress);
			}
		}
	}
}

void CMenus::Connect(const char *pAddress)
{
	if(Client()->State() == IClient::STATE_ONLINE && (ProtectRun() || (GameClient()->CurrentRaceTime() / 60 >= g_Config.m_ClConfirmDisconnectTime && g_Config.m_ClConfirmDisconnectTime >= 0)))
	{
		str_copy(m_aNextServer, pAddress);
		PopupConfirm(Localize("Disconnect"), Localize("Are you sure that you want to disconnect and switch to a different server?"), Localize("Yes"), Localize("No"), &CMenus::PopupConfirmSwitchServer);
	}
	else
	{
		Client()->Connect(pAddress);
	}
}

void CMenus::PopupConfirmSwitchServer()
{
	Client()->Connect(m_aNextServer);
}

void CMenus::RenderServerbrowserFilters(CUIRect View)
{
	const float RowHeight = 18.0f;
	const float FontSize = (RowHeight - 4.0f) * CUi::ms_FontmodHeight; // based on DoButton_CheckBox

	View.Margin(5.0f, &View);

	CUIRect Button;
	View.HSplitBottom(3.0f, &View, nullptr);

	static bool Advanced = false;
	auto FilterCheck = [&](const void *pId, const char *pText, bool On, const CUIRect *pRect) {
		CUIRect Box, Caption;
		pRect->VSplitLeft(18, &Box, &Caption);
		Box.Margin(2, &Box);
		Caption.VSplitLeft(5, nullptr, &Caption);
		Box.Draw(On ? EroThemes::Blend(s_BrowserCard, s_BrowserTheme.m_Accent, .55f) : s_BrowserTheme.m_Text.WithAlpha(Ui()->MouseHovered(pRect) ? .21f : .12f), IGraphics::CORNER_ALL, 3);
		if(On)
		{
			TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			Ui()->DoLabel(&Box, "\uF00C", 10, TEXTALIGN_MC);
			TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
		Ui()->DoLabel(&Caption, pText, 11.5f, TEXTALIGN_ML);
		return Ui()->DoButtonLogic(pId, On, pRect, BUTTONFLAG_LEFT);
	};
	const float Step = Advanced ? 22.f : 29.f;
	View.VMargin(7, &View);
	View.HSplitTop(10, nullptr, &View);
	View.HSplitTop(Step, &Button, &View);
	Button.HMargin((Step - 18) / 2, &Button);
	if(FilterCheck(&g_Config.m_BrFilterEmpty, Localize("Has people playing"), g_Config.m_BrFilterEmpty, &Button))
		g_Config.m_BrFilterEmpty ^= 1;

	View.HSplitTop(Step, &Button, &View);
	Button.HMargin((Step - 18) / 2, &Button);
	if(FilterCheck(&g_Config.m_BrFilterFull, Localize("Server not full"), g_Config.m_BrFilterFull, &Button))
		g_Config.m_BrFilterFull ^= 1;

	View.HSplitTop(Step, &Button, &View);
	Button.HMargin((Step - 18) / 2, &Button);
	if(FilterCheck(&g_Config.m_BrFilterFriends, Localize("Show friends only"), g_Config.m_BrFilterFriends, &Button))
		g_Config.m_BrFilterFriends ^= 1;

	View.HSplitTop(Step, &Button, &View);
	Button.HMargin((Step - 18) / 2, &Button);
	if(ServerBrowser()->CommunityCache().AnyRanksAvailable() && g_Config.m_BrIndicateFinished)
	{
		if(FilterCheck(&g_Config.m_BrFilterUnfinishedMap, Localize("Unfinished map"), g_Config.m_BrFilterUnfinishedMap, &Button))
			g_Config.m_BrFilterUnfinishedMap ^= 1;
	}
	else
	{
		SLabelProperties Props;
		Props.SetColor(s_BrowserTheme.m_Text.WithAlpha(.48f));
		Ui()->DoLabel(&Button, Localize("Unfinished map unavailable"), 11, TEXTALIGN_ML, Props);
	}
	View.HSplitTop(8, nullptr, &View);
	View.HSplitTop(32, &Button, &View);
	CUIRect{Button.x, Button.y, Button.w, 1}.Draw(s_BrowserCard, 0, 0);
	CUIRect{Button.x, Button.y + 31, Button.w, 1}.Draw(s_BrowserCard, 0, 0);
	static CButtonContainer s_Advanced;
	if(Ui()->DoButtonLogic(&s_Advanced, Advanced, &Button, BUTTONFLAG_LEFT))
		Advanced = !Advanced;
	CUIRect Arrow;
	Button.VSplitLeft(21, &Arrow, &Button);
	TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
	Ui()->DoLabel(&Arrow, Advanced ? FontIcon::CHEVRON_DOWN : FontIcon::CHEVRON_RIGHT, 10, TEXTALIGN_MC);
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
	Ui()->DoLabel(&Button, Localize("Advanced filters"), 12.f, TEXTALIGN_ML);
	if(!Advanced)
		return;

	static CScrollRegion s_AdvancedScroll;
	static const auto Style = EroBrowserStyle::ScrollStyle();
	s_AdvancedScroll.Begin(&View, &Style);
	View.h = ServerBrowser()->CommunityCache().CountriesTypesFilterAvailable() ? 300.f : 180.f;
	s_AdvancedScroll.AddRect(View);
	View.HSplitTop(5, nullptr, &View);
	View.HSplitTop(RowHeight, &Button, &View);
	if(FilterCheck(&g_Config.m_BrFilterSpectators, Localize("Count players only"), g_Config.m_BrFilterSpectators, &Button))
		g_Config.m_BrFilterSpectators ^= 1;

	View.HSplitTop(RowHeight, &Button, &View);
	if(FilterCheck(&g_Config.m_BrFilterPw, Localize("No password"), g_Config.m_BrFilterPw, &Button))
		g_Config.m_BrFilterPw ^= 1;

	View.HSplitTop(RowHeight, &Button, &View);
	if(FilterCheck(&g_Config.m_BrFilterLogin, Localize("No login required"), g_Config.m_BrFilterLogin, &Button))
		g_Config.m_BrFilterLogin ^= 1;

	View.HSplitTop(RowHeight, &Button, &View);
	if(FilterCheck(&g_Config.m_BrFilterGametypeStrict, Localize("Strict gametype filter"), g_Config.m_BrFilterGametypeStrict, &Button))
		g_Config.m_BrFilterGametypeStrict ^= 1;

	View.HSplitTop(3.0f, nullptr, &View);
	View.HSplitTop(RowHeight, &Button, &View);
	Ui()->DoLabel(&Button, Localize("Game types:"), FontSize, TEXTALIGN_ML);
	Button.VSplitRight(60.0f, nullptr, &Button);
	static CLineInput s_GametypeInput(g_Config.m_BrFilterGametype, sizeof(g_Config.m_BrFilterGametype));
	if(Ui()->DoEditBox(&s_GametypeInput, &Button, FontSize, IGraphics::CORNER_ALL, {}, &s_BrowserCard))
		Client()->ServerBrowserUpdate();

	// server address
	View.HSplitTop(6.0f, nullptr, &View);
	View.HSplitTop(RowHeight, &Button, &View);
	View.HSplitTop(6.0f, nullptr, &View);
	Ui()->DoLabel(&Button, Localize("Server address:"), FontSize, TEXTALIGN_ML);
	Button.VSplitRight(60.0f, nullptr, &Button);
	static CLineInput s_FilterServerAddressInput(g_Config.m_BrFilterServerAddress, sizeof(g_Config.m_BrFilterServerAddress));
	if(Ui()->DoEditBox(&s_FilterServerAddressInput, &Button, FontSize, IGraphics::CORNER_ALL, {}, &s_BrowserCard))
		Client()->ServerBrowserUpdate();

	// player country
	{
		CUIRect Flag;
		View.HSplitTop(RowHeight, &Button, &View);
		Button.VSplitRight(60.0f, &Button, &Flag);
		if(FilterCheck(&g_Config.m_BrFilterCountry, Localize("Player country:"), g_Config.m_BrFilterCountry, &Button))
			g_Config.m_BrFilterCountry ^= 1;

		const float OldWidth = Flag.w;
		Flag.w = Flag.h * 2.0f;
		Flag.x += (OldWidth - Flag.w) / 2.0f;
		GameClient()->m_CountryFlags.Render(g_Config.m_BrFilterCountryIndex, ColorRGBA(1.0f, 1.0f, 1.0f, Ui()->HotItem() == &g_Config.m_BrFilterCountryIndex ? 1.0f : (g_Config.m_BrFilterCountry ? 0.9f : 0.5f)), Flag.x, Flag.y, Flag.w, Flag.h);

		if(Ui()->DoButtonLogic(&g_Config.m_BrFilterCountryIndex, 0, &Flag, BUTTONFLAG_LEFT))
		{
			static SPopupMenuId s_PopupCountryId;
			static SPopupCountrySelectionContext s_PopupCountryContext;
			s_PopupCountryContext.m_pMenus = this;
			s_PopupCountryContext.m_Selection = g_Config.m_BrFilterCountryIndex;
			s_PopupCountryContext.m_New = true;
			Ui()->DoPopupMenu(&s_PopupCountryId, Flag.x, Flag.y + Flag.h, 490, 210, &s_PopupCountryContext, PopupCountrySelection);
		}
	}

	View.HSplitTop(RowHeight, &Button, &View);
	if(FilterCheck(&g_Config.m_BrFilterConnectingPlayers, Localize("Filter connecting players"), g_Config.m_BrFilterConnectingPlayers, &Button))
		g_Config.m_BrFilterConnectingPlayers ^= 1;

	// map finish filters
	if(ServerBrowser()->CommunityCache().AnyRanksAvailable())
	{
		View.HSplitTop(RowHeight, &Button, &View);
		if(FilterCheck(&g_Config.m_BrIndicateFinished, Localize("Indicate map finish"), g_Config.m_BrIndicateFinished, &Button))
		{
			g_Config.m_BrIndicateFinished ^= 1;
			if(g_Config.m_BrIndicateFinished)
				ServerBrowser()->Refresh(ServerBrowser()->GetCurrentType());
		}

		if(!g_Config.m_BrIndicateFinished)
			g_Config.m_BrFilterUnfinishedMap = 0;
	}

	// countries and types filters
	if(ServerBrowser()->CommunityCache().CountriesTypesFilterAvailable())
	{
		const ColorRGBA ColorActive = ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f);
		const ColorRGBA ColorInactive = ColorRGBA(0.0f, 0.0f, 0.0f, 0.15f);

		CUIRect TabContents, CountriesTab, TypesTab;
		View.HSplitTop(6.0f, nullptr, &View);
		View.HSplitTop(19.0f, &Button, &View);
		View.HSplitTop(std::min(4.0f * 22.0f, View.h), &TabContents, &View);
		Button.VSplitMid(&CountriesTab, &TypesTab);
		TabContents.Draw(ColorActive, IGraphics::CORNER_B, 4.0f);

		enum EFilterTab
		{
			FILTERTAB_COUNTRIES = 0,
			FILTERTAB_TYPES,
		};
		static EFilterTab s_ActiveTab = FILTERTAB_COUNTRIES;

		static CButtonContainer s_CountriesButton;
		if(DoButton_MenuTab(&s_CountriesButton, Localize("Countries"), s_ActiveTab == FILTERTAB_COUNTRIES, &CountriesTab, IGraphics::CORNER_TL, nullptr, &ColorInactive, &ColorActive, nullptr, 4.0f))
		{
			s_ActiveTab = FILTERTAB_COUNTRIES;
		}

		static CButtonContainer s_TypesButton;
		if(DoButton_MenuTab(&s_TypesButton, Localize("Types"), s_ActiveTab == FILTERTAB_TYPES, &TypesTab, IGraphics::CORNER_TR, nullptr, &ColorInactive, &ColorActive, nullptr, 4.0f))
		{
			s_ActiveTab = FILTERTAB_TYPES;
		}

		if(s_ActiveTab == FILTERTAB_COUNTRIES)
		{
			RenderServerbrowserCountriesFilter(TabContents);
		}
		else if(s_ActiveTab == FILTERTAB_TYPES)
		{
			RenderServerbrowserTypesFilter(TabContents);
		}
	}
	s_AdvancedScroll.End();
}

void CMenus::ResetServerbrowserFilters()
{
	EroConnect::Kog = false;
	if(g_EroBrowserStyle)
	{
		g_EroBrowserCategory.clear();
		BrowserPrefs.Save(Storage());
	}
	g_Config.m_BrFilterString[0] = '\0';
	EroConnect::KogQuery[0] = 0;
	g_Config.m_BrExcludeString[0] = '\0';
	g_Config.m_BrFilterFull = 0;
	g_Config.m_BrFilterEmpty = 0;
	g_Config.m_BrFilterSpectators = 0;
	g_Config.m_BrFilterFriends = 0;
	g_Config.m_BrFilterCountry = 0;
	g_Config.m_BrFilterCountryIndex = DefaultConfig::BrFilterCountryIndex;
	g_Config.m_BrFilterPw = 0;
	g_Config.m_BrFilterGametype[0] = '\0';
	g_Config.m_BrFilterGametypeStrict = 0;
	g_Config.m_BrFilterConnectingPlayers = 1;
	g_Config.m_BrFilterServerAddress[0] = '\0';
	g_Config.m_BrFilterLogin = false; // TClient

	if(g_Config.m_UiPage != PAGE_LAN)
	{
		if(ServerBrowser()->CommunityCache().AnyRanksAvailable())
		{
			g_Config.m_BrFilterUnfinishedMap = 0;
		}
		if(g_Config.m_UiPage == PAGE_INTERNET || g_Config.m_UiPage == PAGE_FAVORITES)
		{
			ServerBrowser()->CommunitiesFilter().Clear();
		}
		ServerBrowser()->CountriesFilter().Clear();
		ServerBrowser()->TypesFilter().Clear();
		UpdateCommunityCache(true);
	}

	Client()->ServerBrowserUpdate();
}

void CMenus::RenderServerbrowserDDNetFilter(CUIRect View,
	IFilterList &Filter,
	float ItemHeight, int MaxItems, int ItemsPerRow,
	CScrollRegion &ScrollRegion, std::vector<unsigned char> &vItemIds,
	bool UpdateCommunityCacheOnChange,
	const std::function<const char *(int ItemIndex)> &GetItemName,
	const std::function<void(int ItemIndex, CUIRect Item, const void *pItemId, bool Active)> &RenderItem)
{
	vItemIds.resize(MaxItems);

	auto ScrollParams = EroBrowserStyle::ScrollStyle();
	ScrollParams.m_ScrollUnit = 2.0f * ItemHeight;
	ScrollRegion.Begin(&View, &ScrollParams);

	CUIRect Row;
	int ColumnIndex = 0;
	for(int ItemIndex = 0; ItemIndex < MaxItems; ++ItemIndex)
	{
		CUIRect Item;
		if(ColumnIndex == 0)
			View.HSplitTop(ItemHeight, &Row, &View);
		Row.VSplitLeft(View.w / ItemsPerRow, &Item, &Row);
		ColumnIndex = (ColumnIndex + 1) % ItemsPerRow;
		if(!ScrollRegion.AddRect(Item))
			continue;

		const void *pItemId = &vItemIds[ItemIndex];
		const char *pName = GetItemName(ItemIndex);
		const bool Active = !Filter.Filtered(pName);

		const int Click = Ui()->DoButtonLogic(pItemId, 0, &Item, BUTTONFLAG_ALL);
		if(Click == 1 || Click == 2)
		{
			// left/right click to toggle filter
			if(Filter.Empty())
			{
				if(Click == 1)
				{
					// Left click: when all are active, only activate one and none
					for(int j = 0; j < MaxItems; ++j)
					{
						if(const char *pItemName = GetItemName(j);
							j != ItemIndex &&
							!((&Filter == &ServerBrowser()->CountriesFilter() && str_comp(pItemName, IServerBrowser::COMMUNITY_COUNTRY_NONE) == 0) ||
								(&Filter == &ServerBrowser()->TypesFilter() && str_comp(pItemName, IServerBrowser::COMMUNITY_TYPE_NONE) == 0)))
							Filter.Add(pItemName);
					}
				}
				else if(Click == 2)
				{
					// Right click: when all are active, only deactivate one
					if(MaxItems >= 2)
					{
						Filter.Add(GetItemName(ItemIndex));
					}
				}
			}
			else
			{
				bool AllFilteredExceptUs = true;
				for(int j = 0; j < MaxItems; ++j)
				{
					if(const char *pItemName = GetItemName(j);
						j != ItemIndex && !Filter.Filtered(pItemName) &&
						!((&Filter == &ServerBrowser()->CountriesFilter() && str_comp(pItemName, IServerBrowser::COMMUNITY_COUNTRY_NONE) == 0) ||
							(&Filter == &ServerBrowser()->TypesFilter() && str_comp(pItemName, IServerBrowser::COMMUNITY_TYPE_NONE) == 0)))
					{
						AllFilteredExceptUs = false;
						break;
					}
				}
				// When last one is removed, re-enable all currently selectable items.
				// Don't use Clear, to avoid enabling also currently unselectable items.
				if(AllFilteredExceptUs && Active)
				{
					for(int j = 0; j < MaxItems; ++j)
					{
						Filter.Remove(GetItemName(j));
					}
				}
				else if(Active)
				{
					Filter.Add(pName);
				}
				else
				{
					Filter.Remove(pName);
				}
			}

			Client()->ServerBrowserUpdate();
			if(UpdateCommunityCacheOnChange)
				UpdateCommunityCache(true);
		}
		else if(Click == 3)
		{
			// middle click to reset (re-enable all currently selectable items)
			for(int j = 0; j < MaxItems; ++j)
			{
				Filter.Remove(GetItemName(j));
			}
			Client()->ServerBrowserUpdate();
			if(UpdateCommunityCacheOnChange)
				UpdateCommunityCache(true);
		}

		if(Ui()->HotItem() == pItemId && !ScrollRegion.Animating())
			Item.Draw(s_BrowserCard, IGraphics::CORNER_ALL, 2.0f);
		RenderItem(ItemIndex, Item, pItemId, Active);
	}

	ScrollRegion.End();
}

void CMenus::RenderServerbrowserCommunitiesFilter(CUIRect View)
{
	CUIRect Tab;
	View.HSplitTop(19.0f, &Tab, &View);
	Tab.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.3f), IGraphics::CORNER_T, 4.0f);
	Ui()->DoLabel(&Tab, Localize("Communities"), 12.0f, TEXTALIGN_MC);
	View.Draw(ColorRGBA(0.0f, 0.0f, 0.0f, 0.15f), IGraphics::CORNER_B, 4.0f);

	const int MaxEntries = ServerBrowser()->Communities().size();
	if(MaxEntries == 0)
	{
		CUIRect ErrorLabel;
		View.Margin(5.0f, &ErrorLabel);
		SLabelProperties ErrorLabelProps;
		ErrorLabelProps.m_MaxWidth = ErrorLabel.w;
		ErrorLabelProps.SetColor(ColorRGBA(1.0f, 0.0f, 0.0f, 1.0f));
		Ui()->DoLabel(&ErrorLabel, Localize("Error loading communities"), 10.0f, TEXTALIGN_MC, ErrorLabelProps);
		return;
	}

	const int EntriesPerRow = 1;

	static CScrollRegion s_ScrollRegion;
	static std::vector<unsigned char> s_vItemIds;
	static std::vector<unsigned char> s_vFavoriteButtonIds;

	const float ItemHeight = 13.0f;
	const float Spacing = 2.0f;

	const auto &&GetItemName = [&](int ItemIndex) {
		return ServerBrowser()->Communities()[ItemIndex].Id();
	};
	const auto &&RenderItem = [&](int ItemIndex, CUIRect Item, const void *pItemId, bool Active) {
		const auto &Community = ServerBrowser()->Communities()[ItemIndex];
		const float Alpha = (Active ? 0.9f : 0.2f) + (Ui()->HotItem() == pItemId ? 0.1f : 0.0f);

		CUIRect Icon, NameLabel, PlayerCountIcon, PlayerCountLabel, FavoriteButton;
		Item.VSplitRight(Item.h, &Item, &FavoriteButton);
		Item.HMargin(Spacing, &Item);
		Item.VSplitLeft(Spacing, nullptr, &Item);
		Item.VSplitRight(1.0f, &Item, nullptr);
		Item.VSplitLeft(Item.h * 2.0f, &Icon, &NameLabel);
		NameLabel.VSplitLeft(Spacing, nullptr, &NameLabel);
		NameLabel.VSplitRight(8.0f, &NameLabel, &PlayerCountIcon);
		NameLabel.VSplitRight(25.0f, &NameLabel, &PlayerCountLabel);

		const char *pItemName = Community.Id();
		const CCommunityIcon *pIcon = m_CommunityIcons.Find(pItemName);
		if(pIcon != nullptr)
		{
			m_CommunityIcons.Render(pIcon, Icon, Active);
		}

		TextRender()->TextColor(1.0f, 1.0f, 1.0f, Alpha);
		Ui()->DoLabel(&NameLabel, Community.Name(), NameLabel.h * CUi::ms_FontmodHeight, TEXTALIGN_ML);
		char aNumPlayersLabel[8];
		str_format(aNumPlayersLabel, sizeof(aNumPlayersLabel), "%d", Community.NumPlayers());
		Ui()->DoLabel(&PlayerCountLabel, aNumPlayersLabel, 7.0f, TEXTALIGN_MR);
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		Ui()->DoLabel(&PlayerCountIcon, FontIcon::USER, 7.0f, TEXTALIGN_MC);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		TextRender()->TextColor(TextRender()->DefaultTextColor());

		const bool Favorite = ServerBrowser()->FavoriteCommunitiesFilter().Filtered(pItemName);
		if(DoButton_Favorite(&s_vFavoriteButtonIds[ItemIndex], pItemId, Favorite, &FavoriteButton))
		{
			if(Favorite)
			{
				ServerBrowser()->FavoriteCommunitiesFilter().Remove(pItemName);
			}
			else
			{
				ServerBrowser()->FavoriteCommunitiesFilter().Add(pItemName);
			}
		}
		GameClient()->m_Tooltips.DoToolTip(&s_vFavoriteButtonIds[ItemIndex], &FavoriteButton,
			Favorite ? Localize("Click to remove this community from your favorites.") : Localize("Click to add this community to your favorites."));
	};

	s_vFavoriteButtonIds.resize(MaxEntries);
	RenderServerbrowserDDNetFilter(View, ServerBrowser()->CommunitiesFilter(), ItemHeight + 2.0f * Spacing, MaxEntries, EntriesPerRow, s_ScrollRegion, s_vItemIds, true, GetItemName, RenderItem);
}

void CMenus::RenderServerbrowserCountriesFilter(CUIRect View)
{
	const int MaxEntries = ServerBrowser()->CommunityCache().SelectableCountries().size();
	const int EntriesPerRow = MaxEntries > 8 ? 5 : 4;

	static CScrollRegion s_ScrollRegion;
	static std::vector<unsigned char> s_vItemIds;

	const float ItemHeight = 18.0f;
	const float Spacing = 2.0f;

	const auto &&GetItemName = [&](int ItemIndex) {
		return ServerBrowser()->CommunityCache().SelectableCountries()[ItemIndex]->Name();
	};
	const auto &&RenderItem = [&](int ItemIndex, CUIRect Item, const void *pItemId, bool Active) {
		Item.Margin(Spacing, &Item);
		const float OldWidth = Item.w;
		Item.w = Item.h * 2.0f;
		Item.x += (OldWidth - Item.w) / 2.0f;
		GameClient()->m_CountryFlags.Render(ServerBrowser()->CommunityCache().SelectableCountries()[ItemIndex]->FlagId(), ColorRGBA(1.0f, 1.0f, 1.0f, (Active ? 0.9f : 0.2f) + (Ui()->HotItem() == pItemId ? 0.1f : 0.0f)), Item.x, Item.y, Item.w, Item.h);
	};

	RenderServerbrowserDDNetFilter(View, ServerBrowser()->CountriesFilter(), ItemHeight + 2.0f * Spacing, MaxEntries, EntriesPerRow, s_ScrollRegion, s_vItemIds, false, GetItemName, RenderItem);
}

void CMenus::RenderServerbrowserTypesFilter(CUIRect View)
{
	const int MaxEntries = ServerBrowser()->CommunityCache().SelectableTypes().size();
	const int EntriesPerRow = 3;

	static CScrollRegion s_ScrollRegion;
	static std::vector<unsigned char> s_vItemIds;

	const float ItemHeight = 13.0f;
	const float Spacing = 2.0f;

	const auto &&GetItemName = [&](int ItemIndex) {
		return ServerBrowser()->CommunityCache().SelectableTypes()[ItemIndex]->Name();
	};
	const auto &&RenderItem = [&](int ItemIndex, CUIRect Item, const void *pItemId, bool Active) {
		Item.Margin(Spacing, &Item);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, (Active ? 0.9f : 0.2f) + (Ui()->HotItem() == pItemId ? 0.1f : 0.0f));
		Ui()->DoLabel(&Item, GetItemName(ItemIndex), Item.h * CUi::ms_FontmodHeight, TEXTALIGN_MC);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
	};

	RenderServerbrowserDDNetFilter(View, ServerBrowser()->TypesFilter(), ItemHeight + 2.0f * Spacing, MaxEntries, EntriesPerRow, s_ScrollRegion, s_vItemIds, false, GetItemName, RenderItem);
}

CUi::EPopupMenuFunctionResult CMenus::PopupCountrySelection(void *pContext, CUIRect View, bool Active)
{
	SPopupCountrySelectionContext *pPopupContext = static_cast<SPopupCountrySelectionContext *>(pContext);
	CMenus *pMenus = pPopupContext->m_pMenus;

	static CListBox s_ListBox;
	s_ListBox.SetActive(Active);
	s_ListBox.DoStart(50.0f, pMenus->GameClient()->m_CountryFlags.Num(), 8, 1, -1, &View, false);

	if(pPopupContext->m_New)
	{
		pPopupContext->m_New = false;
		s_ListBox.ScrollToSelected();
	}

	for(size_t i = 0; i < pMenus->GameClient()->m_CountryFlags.Num(); ++i)
	{
		const CCountryFlags::CCountryFlag &Entry = pMenus->GameClient()->m_CountryFlags.GetByIndex(i);

		const CListboxItem Item = s_ListBox.DoNextItem(&Entry, Entry.m_CountryCode == pPopupContext->m_Selection);
		if(!Item.m_Visible)
			continue;

		CUIRect FlagRect, Label;
		Item.m_Rect.Margin(5.0f, &FlagRect);
		FlagRect.HSplitBottom(12.0f, &FlagRect, &Label);
		Label.HSplitTop(2.0f, nullptr, &Label);
		const float OldWidth = FlagRect.w;
		FlagRect.w = FlagRect.h * 2.0f;
		FlagRect.x += (OldWidth - FlagRect.w) / 2.0f;
		pMenus->GameClient()->m_CountryFlags.Render(Entry.m_CountryCode, ColorRGBA(1.0f, 1.0f, 1.0f, 1.0f), FlagRect.x, FlagRect.y, FlagRect.w, FlagRect.h);

		pMenus->Ui()->DoLabel(&Label, Entry.m_aCountryCodeString, 10.0f, TEXTALIGN_MC);
	}

	const int NewSelected = s_ListBox.DoEnd();
	pPopupContext->m_Selection = NewSelected >= 0 ? pMenus->GameClient()->m_CountryFlags.GetByIndex(NewSelected).m_CountryCode : CountryCode::DEFAULT;
	if(s_ListBox.WasItemSelected() || s_ListBox.WasItemActivated())
	{
		g_Config.m_BrFilterCountry = 1;
		g_Config.m_BrFilterCountryIndex = pPopupContext->m_Selection;
		pMenus->Client()->ServerBrowserUpdate();
		return CUi::POPUP_CLOSE_CURRENT;
	}

	return CUi::POPUP_KEEP_OPEN;
}

void CMenus::RenderServerbrowserInfo(CUIRect View)
{
	const CServerInfo *pSelectedServer = ServerBrowser()->SortedGet(m_SelectedIndex);

	const float RowHeight = 18.0f;
	const float FontSize = (RowHeight - 4.0f) * CUi::ms_FontmodHeight; // based on DoButton_CheckBox

	CUIRect ServerDetails, Scoreboard;
	View.HSplitTop(184.f, &ServerDetails, &Scoreboard);

	if(pSelectedServer)
	{
		ServerDetails.Margin(5.0f, &ServerDetails);

		{
			CUIRect Row;
			ServerDetails.HSplitTop(22, &Row, &ServerDetails);
			SLabelProperties Label;
			CUIRect Online;
			Row.VSplitRight(54, &Row, &Online);
			char aCount[32] = "Ero · —";
			const int Count = EroPresence::Room(pSelectedServer->m_aAddress);
			if(Count >= 0)
				str_format(aCount, sizeof(aCount), "Ero · %d", Count);
			Ui()->DoLabel(&Online, aCount, 10, TEXTALIGN_MR);
			Label.m_MaxWidth = Row.w;
			Label.m_EllipsisAtEnd = true;
			Ui()->DoLabel(&Row, pSelectedServer->m_aName, 13, TEXTALIGN_ML, Label);
			auto Detail = [&](const char *pTitle, const char *pValue) {
				CUIRect Key;
				ServerDetails.HSplitTop(16, &Row, &ServerDetails);
				Row.VSplitLeft(80, &Key, &Row);
				Ui()->DoLabel(&Key, pTitle, FontSize, TEXTALIGN_ML);
				Label.m_MaxWidth = Row.w;
				Ui()->DoLabel(&Row, pValue, FontSize, TEXTALIGN_ML, Label);
			};
			Detail(Localize("Map"), pSelectedServer->m_aMap);
			char aStatus[128];
			str_format(aStatus, sizeof(aStatus), "%d/%d  ·  %s", ServerBrowser()->Players(*pSelectedServer), ServerBrowser()->Max(*pSelectedServer),
				Localize(pSelectedServer->m_Flags & SERVER_FLAG_PASSWORD ? "Password required" : pSelectedServer->m_RequiresLogin ? "Login required" : "Open server"));
			Detail(Localize("Players"), aStatus);
		}
		if(g_EroBrowserStyle)
		{
			CUIRect Row;
			ServerDetails.HSplitTop(22, &Row, &ServerDetails);
			CUIRect ConnectButton, TagButton;
			Row.VSplitMid(&ConnectButton, &TagButton, 3);
			static CButtonContainer s_Join, s_Tag;
			if(DoButton_Menu(&s_Join, Localize("Connect"), 0, &ConnectButton, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard))
				Connect(pSelectedServer->m_aAddress);
			if(pSelectedServer->m_Favorite != TRISTATE::NONE)
			{
				auto &Tags = BrowserPrefs.m_Tags;
				const auto Current = Tags.find(pSelectedServer->m_aAddress);
				const auto Color = Current != Tags.end() ? EroThemes::Blend(s_BrowserCard, s_aTagColors[Current->second], .38f) : s_BrowserCard;
				if(DoButton_Menu(&s_Tag, Localize("Color label"), Current != Tags.end(), &TagButton, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, Color))
				{
					if(Current != Tags.end() && Current->second == 2)
						Tags.erase(Current);
					else if(Current != Tags.end())
						++Current->second;
					else if(Tags.size() < 256)
						Tags.emplace(pSelectedServer->m_aAddress, 0);
					BrowserPrefs.Save(Storage());
				}
			}
		}

		// copy info button
		{
			CUIRect Button;
			ServerDetails.HSplitBottom(20.f, &ServerDetails, &Button);
			static CButtonContainer s_CopyButton;
			if(DoButton_Menu(&s_CopyButton, Localize("Copy info"), 0, &Button, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard))
			{
				char aInfo[256];
				str_format(
					aInfo,
					sizeof(aInfo),
					"%s\n"
					"Address: ddnet://%s\n",
					pSelectedServer->m_aName,
					pSelectedServer->m_aAddress);
				Input()->SetClipboardText(aInfo);
			}
		}

		// favorite checkbox
		{
			CUIRect ButtonAddFav, ButtonLeakIp;
			ServerDetails.HSplitBottom(2.0f, &ServerDetails, nullptr);
			ServerDetails.HSplitBottom(RowHeight, &ServerDetails, &ButtonAddFav);
			ServerDetails.HSplitBottom(2.0f, &ServerDetails, nullptr);
			ButtonAddFav.VSplitMid(&ButtonAddFav, &ButtonLeakIp);
			static int s_AddFavButton = 0;
			if(DoButton_CheckBox_Tristate(&s_AddFavButton, Localize("Favorite"), pSelectedServer->m_Favorite, &ButtonAddFav))
			{
				if(pSelectedServer->m_Favorite != TRISTATE::NONE)
				{
					Favorites()->Remove(pSelectedServer->m_aAddresses, pSelectedServer->m_NumAddresses);
				}
				else
				{
					Favorites()->Add(pSelectedServer->m_aAddresses, pSelectedServer->m_NumAddresses);
					if(g_Config.m_UiPage == PAGE_LAN)
					{
						Favorites()->AllowPing(pSelectedServer->m_aAddresses, pSelectedServer->m_NumAddresses, true);
					}
				}
				Client()->ServerBrowserUpdate();
			}
			if(pSelectedServer->m_Favorite != TRISTATE::NONE)
			{
				static int s_LeakIpButton = 0;
				if(DoButton_CheckBox_Tristate(&s_LeakIpButton, Localize("Leak IP"), pSelectedServer->m_FavoriteAllowPing, &ButtonLeakIp))
				{
					Favorites()->AllowPing(pSelectedServer->m_aAddresses, pSelectedServer->m_NumAddresses, pSelectedServer->m_FavoriteAllowPing == TRISTATE::NONE);
					Client()->ServerBrowserUpdate();
				}
			}
		}

		CUIRect LeftColumn, RightColumn, Row;
		ServerDetails.VSplitLeft(80.0f, &LeftColumn, &RightColumn);

		LeftColumn.HSplitTop(15.0f, &Row, &LeftColumn);
		Ui()->DoLabel(&Row, Localize("Version"), FontSize, TEXTALIGN_ML);

		RightColumn.HSplitTop(15.0f, &Row, &RightColumn);
		Ui()->DoLabel(&Row, pSelectedServer->m_aVersion, FontSize, TEXTALIGN_ML);

		LeftColumn.HSplitTop(15.0f, &Row, &LeftColumn);
		Ui()->DoLabel(&Row, Localize("Game type"), FontSize, TEXTALIGN_ML);

		SLabelProperties GameTypeLabelProps;
		if(g_Config.m_UiColorizeGametype)
		{
			GameTypeLabelProps.SetColor(EroThemes::Blend(ColorRGBA(0xbdbdc5u), pSelectedServer->m_GametypeColor, .15f));
		}
		RightColumn.HSplitTop(15.0f, &Row, &RightColumn);
		Ui()->DoLabel(&Row, pSelectedServer->m_aGameType, FontSize, TEXTALIGN_ML, GameTypeLabelProps);

		LeftColumn.HSplitTop(15.0f, &Row, &LeftColumn);
		Ui()->DoLabel(&Row, Localize("Ping"), FontSize, TEXTALIGN_ML);

		SLabelProperties PingLabelProps;
		PingLabelProps.SetColor(BrowserPing(*pSelectedServer));
		char aPingLabel[8];
		FormatServerbrowserPing(aPingLabel, pSelectedServer);
		RightColumn.HSplitTop(15.0f, &Row, &RightColumn);
		Ui()->DoLabel(&Row, aPingLabel, FontSize, TEXTALIGN_ML, PingLabelProps);

		const bool Official = str_comp(pSelectedServer->m_aCommunityId, IServerBrowser::COMMUNITY_DDNET) == 0;
		if(auto *pPreview = s_Previews.Lookup(GameClient(), Http(), Official ? pSelectedServer->m_aMap : ""); pPreview && Scoreboard.h > 94)
		{
			CUIRect Image;
			const float H = std::min(Scoreboard.w * .625f, s_Previews.m_Expanded ? Scoreboard.h - 30 : 58.f);
			Scoreboard.HSplitTop(H, &Image, &Scoreboard);
			Image.VMargin((Image.w - H * 1.6f) / 2, &Image);
			Graphics()->TextureSet(pPreview->m_Texture);
			Graphics()->QuadsBegin();
			IGraphics::CQuadItem Quad(Image.x, Image.y, Image.w, Image.h);
			Graphics()->QuadsDrawTL(&Quad, 1);
			Graphics()->QuadsEnd();
			if(Ui()->DoButtonLogic(pPreview, 0, &Image, BUTTONFLAG_LEFT))
				s_Previews.m_Expanded = !s_Previews.m_Expanded;
		}
		RenderServerbrowserInfoScoreboard(Scoreboard, pSelectedServer);
	}
	else
	{
		Ui()->DoLabel(&ServerDetails, Localize("No server selected"), FontSize, TEXTALIGN_MC);
	}
}

void CMenus::RenderServerbrowserInfoScoreboard(CUIRect View, const CServerInfo *pSelectedServer)
{
	const float FontSize = 10.0f;

	static CListBox s_ListBox;
	View.VSplitLeft(5.0f, nullptr, &View);
	static const auto ScrollStyle = EroBrowserStyle::ScrollStyle();
	s_ListBox.DoAutoSpacing(1.f);
	s_ListBox.SetScrollbarWidth(ScrollStyle.m_ScrollbarThickness);
	s_ListBox.SetScrollbarMargin(ScrollStyle.m_ScrollbarMargin);
	s_ListBox.DoStart(23.f, (int)pSelectedServer->m_vClients.size(), 1, 3, -1, &View, false, IGraphics::CORNER_NONE, true, &ScrollStyle);

	for(size_t i = 0; i < pSelectedServer->m_vClients.size(); i++)
	{
		const CServerInfo::CClient &CurrentClient = pSelectedServer->m_vClients[i];
		const CListboxItem Item = s_ListBox.DoNextItem(&CurrentClient);
		if(!Item.m_Visible)
			continue;

		CUIRect Skin, Name, Clan, Score, Flag;
		Name = Item.m_Rect;

		const ColorRGBA Color = PlayerBackgroundColor(CurrentClient.m_FriendState == IFriends::FRIEND_PLAYER, CurrentClient.m_FriendState == IFriends::FRIEND_CLAN, CurrentClient.m_Afk, false, false);
		Name.Draw(Color, IGraphics::CORNER_ALL, 4.0f);
		Name.VSplitLeft(1.0f, nullptr, &Name);
		Name.VSplitLeft(34.0f, &Score, &Name);
		Name.VSplitLeft(18.0f, &Skin, &Name);
		Name.VSplitRight(26.0f, &Name, &Flag);
		Flag.HMargin(6.0f, &Flag);
		Name.HSplitTop(12.0f, &Name, &Clan);

		// score
		char aTemp[16];
		if(!CurrentClient.m_Player)
		{
			str_copy(aTemp, "SPEC");
		}
		else if(pSelectedServer->m_ClientScoreKind == CServerInfo::CLIENT_SCORE_KIND_POINTS)
		{
			str_format(aTemp, sizeof(aTemp), "%d", CurrentClient.m_Score);
		}
		else
		{
			std::optional<int> Time = {};

			if(pSelectedServer->m_ClientScoreKind == CServerInfo::CLIENT_SCORE_KIND_TIME_BACKCOMPAT)
			{
				const int TempTime = absolute(CurrentClient.m_Score);
				if(TempTime != 0 && TempTime != 9999)
					Time = TempTime;
			}
			else
			{
				// CServerInfo::CLIENT_SCORE_KIND_POINTS
				if(CurrentClient.m_Score >= 0)
					Time = CurrentClient.m_Score;
			}

			if(Time.has_value())
			{
				str_time((int64_t)Time.value() * 100, ETimeFormat::HOURS, aTemp, sizeof(aTemp));
			}
			else
			{
				aTemp[0] = '\0';
			}
		}

		Ui()->DoLabel(&Score, aTemp, FontSize, TEXTALIGN_ML);

		// render tee if available
		if(CurrentClient.m_aSkin[0] != '\0')
		{
			const CTeeRenderInfo TeeInfo = GetTeeRenderInfo(vec2(Skin.w, Skin.h), CurrentClient.m_aSkin, CurrentClient.m_CustomSkinColors, CurrentClient.m_CustomSkinColorBody, CurrentClient.m_CustomSkinColorFeet);
			const CAnimState *pIdleState = CAnimState::GetIdle();
			vec2 OffsetToMid;
			CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdleState, &TeeInfo, OffsetToMid);
			const vec2 TeeRenderPos = vec2(Skin.x + TeeInfo.m_Size / 2.0f, Skin.y + Skin.h / 2.0f + OffsetToMid.y);
			RenderTools()->RenderTee(pIdleState, &TeeInfo, CurrentClient.m_Afk ? EMOTE_BLINK : EMOTE_NORMAL, vec2(1.0f, 0.0f), TeeRenderPos);
			Ui()->DoButtonLogic(&CurrentClient.m_aSkin, 0, &Skin, BUTTONFLAG_NONE);
			GameClient()->m_Tooltips.DoToolTip(&CurrentClient.m_aSkin, &Skin, CurrentClient.m_aSkin);
		}
		else if(CurrentClient.m_aaSkin7[protocol7::SKINPART_BODY][0] != '\0')
		{
			CTeeRenderInfo TeeInfo;
			TeeInfo.m_Size = std::min(Skin.w, Skin.h);
			for(int Part = 0; Part < protocol7::NUM_SKINPARTS; Part++)
			{
				GameClient()->m_Skins7.FindSkinPart(Part, CurrentClient.m_aaSkin7[Part], true)->ApplyTo(TeeInfo.m_aSixup[g_Config.m_ClDummy]);
				GameClient()->m_Skins7.ApplyColorTo(TeeInfo.m_aSixup[g_Config.m_ClDummy], CurrentClient.m_aUseCustomSkinColor7[Part], CurrentClient.m_aCustomSkinColor7[Part], Part);
			}
			const CAnimState *pIdleState = CAnimState::GetIdle();
			vec2 OffsetToMid;
			CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdleState, &TeeInfo, OffsetToMid);
			const vec2 TeeRenderPos = vec2(Skin.x + TeeInfo.m_Size / 2.0f, Skin.y + Skin.h / 2.0f + OffsetToMid.y);
			RenderTools()->RenderTee(pIdleState, &TeeInfo, CurrentClient.m_Afk ? EMOTE_BLINK : EMOTE_NORMAL, vec2(1.0f, 0.0f), TeeRenderPos);
		}

		// name
		CTextCursor NameCursor;
		NameCursor.SetPosition(vec2(Name.x, Name.y + (Name.h - (FontSize - 1.0f)) / 2.0f));
		NameCursor.m_FontSize = FontSize - 1.0f;
		NameCursor.m_Flags |= TEXTFLAG_STOP_AT_END;
		NameCursor.m_LineWidth = Name.w;
		const char *pName = CurrentClient.m_aName;
		bool Printed = false;
		if(EroConnect::Query()[0])
			Printed = PrintHighlighted(pName, [&](const char *pFilteredStr, const int FilterLen) {
				TextRender()->TextEx(&NameCursor, pName, (int)(pFilteredStr - pName));
				TextRender()->TextColor(HIGHLIGHTED_TEXT_COLOR);
				TextRender()->TextEx(&NameCursor, pFilteredStr, FilterLen);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
				TextRender()->TextEx(&NameCursor, pFilteredStr + FilterLen, -1);
			});
		if(!Printed)
			TextRender()->TextEx(&NameCursor, pName, -1);

		// clan
		CTextCursor ClanCursor;
		ClanCursor.SetPosition(vec2(Clan.x, Clan.y + (Clan.h - (FontSize - 2.0f)) / 2.0f));
		ClanCursor.m_FontSize = FontSize - 2.0f;
		ClanCursor.m_Flags |= TEXTFLAG_STOP_AT_END;
		ClanCursor.m_LineWidth = Clan.w;
		const char *pClan = CurrentClient.m_aClan;
		Printed = false;
		if(EroConnect::Query()[0])
			Printed = PrintHighlighted(pClan, [&](const char *pFilteredStr, const int FilterLen) {
				TextRender()->TextEx(&ClanCursor, pClan, (int)(pFilteredStr - pClan));
				TextRender()->TextColor(s_BrowserTheme.m_Accent);
				TextRender()->TextEx(&ClanCursor, pFilteredStr, FilterLen);
				TextRender()->TextColor(TextRender()->DefaultTextColor());
				TextRender()->TextEx(&ClanCursor, pFilteredStr + FilterLen, -1);
			});
		if(!Printed)
			TextRender()->TextEx(&ClanCursor, pClan, -1);

		// flag
		GameClient()->m_CountryFlags.Render(CurrentClient.m_Country, ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f), Flag.x, Flag.y, Flag.w, Flag.h);
	}

	const int NewSelected = s_ListBox.DoEnd();
	if(s_ListBox.WasItemSelected())
	{
		const CServerInfo::CClient &SelectedClient = pSelectedServer->m_vClients[NewSelected];
		EroFriends::Popup(GameClient(), SelectedClient.m_aName, SelectedClient.m_aClan);
	}
}

void CMenus::RenderServerbrowserFriends(CUIRect View)
{
	if(EroFriends::Browser(GameClient(), View, [](CGameClient *G, const char *pAddress) { G->m_Menus.Connect(pAddress); }))
		return;
	const float FontSize = 10.0f;
	static bool s_aListExtended[NUM_FRIEND_TYPES] = {true, true, false};
	const float SpacingH = 1.5f;

	CUIRect List, ServerFriends;
	View.HSplitBottom(GameClient()->Friends()->NumFriends() < IFriends::MAX_FRIENDS ? 34.f : 0.f, &List, &ServerFriends);
	List.HSplitTop(5.0f, nullptr, &List);
	List.VSplitLeft(5.0f, nullptr, &List);

	// The stock player, clan and offline groups share the same browser snapshots.
	static unsigned Servers = ~0u, Contacts = ~0u;
	static bool HasFriend = false, HasClan = false;
	static int Ignore = -1;
	m_pRemoveFriend = nullptr;
	if(Servers != EroServersRevision || Contacts != EroContactsRevision || Ignore != g_Config.m_ClFriendsIgnoreClan)
	{
		Servers = EroServersRevision;
		Contacts = EroContactsRevision;
		Ignore = g_Config.m_ClFriendsIgnoreClan;
		for(auto &vFriends : m_avFriends)
			vFriends.clear();
		m_avFriends[FRIEND_OFF].reserve(GameClient()->Friends()->NumFriends());
		for(int FriendIndex = 0; FriendIndex < GameClient()->Friends()->NumFriends(); ++FriendIndex)
		{
			m_avFriends[FRIEND_OFF].emplace_back(GameClient()->Friends()->GetFriend(FriendIndex));
		}
		HasFriend = std::any_of(m_avFriends[FRIEND_OFF].begin(), m_avFriends[FRIEND_OFF].end(), [&](const auto &Friend) {
			return Friend.Name()[0] != '\0';
		}),
		     HasClan = std::any_of(m_avFriends[FRIEND_OFF].begin(), m_avFriends[FRIEND_OFF].end(), [&](const auto &Friend) {
			     return Friend.Name()[0] == '\0';
		     });

		for(int ServerIndex = 0; ServerIndex < ServerBrowser()->NumServers(); ++ServerIndex)
		{
			const CServerInfo *pEntry = ServerBrowser()->Get(ServerIndex);
			if(pEntry->m_FriendState == IFriends::FRIEND_NO)
				continue;

			for(const CServerInfo::CClient &CurrentClient : pEntry->m_vClients)
			{
				if(CurrentClient.m_FriendState == IFriends::FRIEND_NO)
					continue;

				const int FriendIndex = CurrentClient.m_FriendState == IFriends::FRIEND_PLAYER ? FRIEND_PLAYER_ON : FRIEND_CLAN_ON;
				m_avFriends[FriendIndex].emplace_back(CurrentClient, pEntry);
				const auto &&RemovalPredicate = [CurrentClient](const CFriendItem &Friend) {
					return (Friend.Name()[0] == '\0' || str_comp(Friend.Name(), CurrentClient.m_aName) == 0) && ((Friend.Name()[0] != '\0' && g_Config.m_ClFriendsIgnoreClan) || str_comp(Friend.Clan(), CurrentClient.m_aClan) == 0);
				};
				m_avFriends[FRIEND_OFF].erase(std::remove_if(m_avFriends[FRIEND_OFF].begin(), m_avFriends[FRIEND_OFF].end(), RemovalPredicate), m_avFriends[FRIEND_OFF].end());
			}
		}
		for(auto &vFriends : m_avFriends)
			std::sort(vFriends.begin(), vFriends.end());

	}

	// friends list
	static CScrollRegion s_ScrollRegion;
	auto ScrollParams = EroBrowserStyle::ScrollStyle();
	ScrollParams.m_ScrollUnit = 80.0f;
	ScrollParams.m_ForceShowScrollbar = true;
	s_ScrollRegion.Begin(&List, &ScrollParams);

	char aBuf[256];
	for(size_t FriendType = 0; FriendType < NUM_FRIEND_TYPES; ++FriendType)
	{
		// header
		CUIRect Header, GroupIcon, GroupLabel;
		List.HSplitTop(ms_ListheaderHeight, &Header, &List);
		s_ScrollRegion.AddRect(Header);
		Header.Draw(s_BrowserCard, IGraphics::CORNER_ALL, 4.f);
		Header.VSplitLeft(Header.h, &GroupIcon, &GroupLabel);
		GroupIcon.Margin(2.0f, &GroupIcon);
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->TextColor(Ui()->HotItem() == &s_aListExtended[FriendType] ? TextRender()->DefaultTextColor() : ColorRGBA(0.6f, 0.6f, 0.6f, 1.0f));
		Ui()->DoLabel(&GroupIcon, s_aListExtended[FriendType] ? FontIcon::SQUARE_MINUS : FontIcon::SQUARE_PLUS, GroupIcon.h * CUi::ms_FontmodHeight, TEXTALIGN_MC);
		TextRender()->TextColor(TextRender()->DefaultTextColor());
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		switch(FriendType)
		{
		case FRIEND_PLAYER_ON:
			str_format(aBuf, sizeof(aBuf), Localize("Online friends (%d)"), (int)m_avFriends[FriendType].size());
			break;
		case FRIEND_CLAN_ON:
			str_format(aBuf, sizeof(aBuf), Localize("Online clanmates (%d)"), (int)m_avFriends[FriendType].size());
			break;
		case FRIEND_OFF:
			str_format(aBuf, sizeof(aBuf), Localize("Offline (%d)", "friends (server browser)"), (int)m_avFriends[FriendType].size());
			break;
		default:
			dbg_assert_failed("FriendType invalid");
		}
		Ui()->DoLabel(&GroupLabel, aBuf, FontSize, TEXTALIGN_ML);
		if(Ui()->DoButtonLogic(&s_aListExtended[FriendType], 0, &Header, BUTTONFLAG_LEFT))
		{
			s_aListExtended[FriendType] = !s_aListExtended[FriendType];
		}

		// entries
		if(s_aListExtended[FriendType])
		{
			for(size_t FriendIndex = 0; FriendIndex < m_avFriends[FriendType].size(); ++FriendIndex)
			{
				// space
				{
					CUIRect Space;
					List.HSplitTop(SpacingH, &Space, &List);
					s_ScrollRegion.AddRect(Space);
				}

				CUIRect Rect;
				const auto &Friend = m_avFriends[FriendType][FriendIndex];
				List.HSplitTop(11.0f + 10.0f + 2 * 2.0f + 1.0f + (Friend.ServerInfo() == nullptr ? 0.0f : 10.0f), &Rect, &List);
				s_ScrollRegion.AddRect(Rect);
				if(s_ScrollRegion.RectClipped(Rect))
					continue;

				const bool Inside = Ui()->HotItem() == Friend.ListItemId() || Ui()->HotItem() == Friend.RemoveButtonId() || Ui()->HotItem() == Friend.CommunityTooltipId() || Ui()->HotItem() == Friend.SkinTooltipId();
				int ButtonResult = Ui()->DoButtonLogic(Friend.ListItemId(), 0, &Rect, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
				if(ButtonResult == 2 && Friend.Name()[0])
					EroFriends::Popup(GameClient(), Friend.Name(), Friend.Clan());

				if(Friend.ServerInfo() || Friend.Name()[0])
					GameClient()->m_Tooltips.DoToolTip(Friend.ListItemId(), &Rect, Friend.ServerInfo() ? Localize("Click to join. Right-click for player actions.") : Localize("Right-click for player actions."));

				// Compare unsorted server id of the friend with the unsorted id of the currently selected server
				bool InSelectedServer = m_SelectedIndex >= 0 && Friend.ServerInfo() && Friend.ServerInfo()->m_ServerIndex == ServerBrowser()->SortedGet(m_SelectedIndex)->m_ServerIndex;

				const ColorRGBA Color = PlayerBackgroundColor(FriendType == FRIEND_PLAYER_ON, FriendType == FRIEND_CLAN_ON, FriendType == FRIEND_OFF ? true : Friend.IsAfk(), InSelectedServer, Inside);
				Rect.Draw(Color, IGraphics::CORNER_ALL, 5.0f);
				Rect.Margin(2.0f, &Rect);

				CUIRect RemoveButton, NameLabel, ClanLabel, InfoLabel;
				Rect.HSplitTop(16.0f, &RemoveButton, nullptr);
				RemoveButton.VSplitRight(13.0f, nullptr, &RemoveButton);
				RemoveButton.HMargin((RemoveButton.h - RemoveButton.w) / 2.0f, &RemoveButton);
				Rect.VSplitLeft(2.0f, nullptr, &Rect);

				if(Friend.ServerInfo())
					Rect.HSplitBottom(10.0f, &Rect, &InfoLabel);
				Rect.HSplitTop(11.0f + 10.0f, &Rect, nullptr);

				// tee
				CUIRect Skin;
				Rect.VSplitLeft(Rect.h, &Skin, &Rect);
				Rect.VSplitLeft(2.0f, nullptr, &Rect);
				if(Friend.Skin()[0] != '\0')
				{
					const CTeeRenderInfo TeeInfo = GetTeeRenderInfo(vec2(Skin.w, Skin.h), Friend.Skin(), Friend.CustomSkinColors(), Friend.CustomSkinColorBody(), Friend.CustomSkinColorFeet());
					const CAnimState *pIdleState = CAnimState::GetIdle();
					vec2 OffsetToMid;
					CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdleState, &TeeInfo, OffsetToMid);
					const vec2 TeeRenderPos = vec2(Skin.x + Skin.w / 2.0f, Skin.y + Skin.h * 0.55f + OffsetToMid.y);
					RenderTools()->RenderTee(pIdleState, &TeeInfo, Friend.IsAfk() ? EMOTE_BLINK : EMOTE_NORMAL, vec2(1.0f, 0.0f), TeeRenderPos);
					Ui()->DoButtonLogic(Friend.SkinTooltipId(), 0, &Skin, BUTTONFLAG_NONE);
					GameClient()->m_Tooltips.DoToolTip(Friend.SkinTooltipId(), &Skin, Friend.Skin());
				}
				else if(Friend.Skin7(protocol7::SKINPART_BODY)[0] != '\0')
				{
					CTeeRenderInfo TeeInfo;
					TeeInfo.m_Size = std::min(Skin.w, Skin.h);
					for(int Part = 0; Part < protocol7::NUM_SKINPARTS; Part++)
					{
						GameClient()->m_Skins7.FindSkinPart(Part, Friend.Skin7(Part), true)->ApplyTo(TeeInfo.m_aSixup[g_Config.m_ClDummy]);
						GameClient()->m_Skins7.ApplyColorTo(TeeInfo.m_aSixup[g_Config.m_ClDummy], Friend.UseCustomSkinColor7(Part), Friend.CustomSkinColor7(Part), Part);
					}
					const CAnimState *pIdleState = CAnimState::GetIdle();
					vec2 OffsetToMid;
					CRenderTools::GetRenderTeeOffsetToRenderedTee(pIdleState, &TeeInfo, OffsetToMid);
					const vec2 TeeRenderPos = vec2(Skin.x + Skin.w / 2.0f, Skin.y + Skin.h * 0.55f + OffsetToMid.y);
					RenderTools()->RenderTee(pIdleState, &TeeInfo, Friend.IsAfk() ? EMOTE_BLINK : EMOTE_NORMAL, vec2(1.0f, 0.0f), TeeRenderPos);
				}
				Rect.HSplitTop(11.0f, &NameLabel, &ClanLabel);

				// name
				Ui()->DoLabel(&NameLabel, Friend.Name(), FontSize - 1.0f, TEXTALIGN_ML);

				// clan
				Ui()->DoLabel(&ClanLabel, Friend.Clan(), FontSize - 2.0f, TEXTALIGN_ML);

				// server info
				if(Friend.ServerInfo())
				{
					// community icon
					const CCommunity *pCommunity = ServerBrowser()->Community(Friend.ServerInfo()->m_aCommunityId);
					if(pCommunity != nullptr)
					{
						const CCommunityIcon *pIcon = m_CommunityIcons.Find(pCommunity->Id());
						if(pIcon != nullptr)
						{
							CUIRect CommunityIcon;
							InfoLabel.VSplitLeft(21.0f, &CommunityIcon, &InfoLabel);
							InfoLabel.VSplitLeft(2.0f, nullptr, &InfoLabel);
							m_CommunityIcons.Render(pIcon, CommunityIcon, true);
							Ui()->DoButtonLogic(Friend.CommunityTooltipId(), 0, &CommunityIcon, BUTTONFLAG_NONE);
							GameClient()->m_Tooltips.DoToolTip(Friend.CommunityTooltipId(), &CommunityIcon, pCommunity->Name());
						}
					}

					// server info text
					char aLatency[16];
					FormatServerbrowserPing(aLatency, Friend.ServerInfo());
					if(aLatency[0] != '\0')
						str_format(aBuf, sizeof(aBuf), "%s | %s | %s", Friend.ServerInfo()->m_aMap, Friend.ServerInfo()->m_aGameType, aLatency);
					else
						str_format(aBuf, sizeof(aBuf), "%s | %s", Friend.ServerInfo()->m_aMap, Friend.ServerInfo()->m_aGameType);
					Ui()->DoLabel(&InfoLabel, aBuf, FontSize - 2.0f, TEXTALIGN_ML);
				}

				// remove button
				if(Inside)
				{
					TextRender()->TextColor(Ui()->HotItem() == Friend.RemoveButtonId() ? TextRender()->DefaultTextColor() : ColorRGBA(0.4f, 0.4f, 0.4f, 1.0f));
					TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
					TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
					Ui()->DoLabel(&RemoveButton, FontIcon::TRASH, RemoveButton.h * CUi::ms_FontmodHeight, TEXTALIGN_MC);
					TextRender()->SetRenderFlags(0);
					TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
					TextRender()->TextColor(TextRender()->DefaultTextColor());
					if(Ui()->DoButtonLogic(Friend.RemoveButtonId(), 0, &RemoveButton, BUTTONFLAG_LEFT))
					{
						m_pRemoveFriend = &Friend;
						ButtonResult = 0;
					}
					GameClient()->m_Tooltips.DoToolTip(Friend.RemoveButtonId(), &RemoveButton, Friend.FriendState() == IFriends::FRIEND_PLAYER ? Localize("Click to remove this player from your friends list.") : Localize("Click to remove this clan from your friends list."));
				}

				// handle click and double click on item
				if(ButtonResult == 1 && Friend.ServerInfo())
				{
					str_copy(g_Config.m_UiServerAddress, Friend.ServerInfo()->m_aAddress);
					m_ServerBrowserShouldRevealSelection = true;
					Connect(g_Config.m_UiServerAddress);
				}
			}

			// Render empty description
			const char *pText = nullptr;
			if(FriendType == FRIEND_PLAYER_ON && !HasFriend)
				pText = Localize("Add friends by entering their name below or by clicking their name in the player list.");
			else if(FriendType == FRIEND_CLAN_ON && !HasClan)
				pText = Localize("Add clanmates by entering their clan below and leaving the name blank.");
			if(pText != nullptr)
			{
				const float DescriptionMargin = 2.0f;
				const STextBoundingBox BoundingBox = TextRender()->TextBoundingBox(FontSize, pText, -1, List.w - 2 * DescriptionMargin);
				CUIRect EmptyDescription;
				List.HSplitTop(BoundingBox.m_H + 2 * DescriptionMargin, &EmptyDescription, &List);
				s_ScrollRegion.AddRect(EmptyDescription);
				EmptyDescription.Margin(DescriptionMargin, &EmptyDescription);
				SLabelProperties DescriptionProps;
				DescriptionProps.m_MaxWidth = EmptyDescription.w;
				Ui()->DoLabel(&EmptyDescription, pText, FontSize, TEXTALIGN_ML, DescriptionProps);
			}
		}

		// space
		{
			CUIRect Space;
			List.HSplitTop(SpacingH, &Space, &List);
			s_ScrollRegion.AddRect(Space);
		}
	}
	s_ScrollRegion.End();

	if(m_pRemoveFriend != nullptr)
	{
		char aMessage[256];
		str_format(aMessage, sizeof(aMessage),
			m_pRemoveFriend->FriendState() == IFriends::FRIEND_PLAYER ? Localize("Are you sure that you want to remove the player '%s' from your friends list?") : Localize("Are you sure that you want to remove the clan '%s' from your friends list?"),
			m_pRemoveFriend->FriendState() == IFriends::FRIEND_PLAYER ? m_pRemoveFriend->Name() : m_pRemoveFriend->Clan());
		PopupConfirm(Localize("Remove friend"), aMessage, Localize("Yes"), Localize("No"), &CMenus::PopupConfirmRemoveFriend);
	}

	// add friend
	if(GameClient()->Friends()->NumFriends() < IFriends::MAX_FRIENDS)
	{
		CUIRect Button, Name, Clan;
		ServerFriends.Margin(5, &ServerFriends);
		ServerFriends.VSplitRight(82, &ServerFriends, &Button);
		ServerFriends.VSplitRight(4, &ServerFriends, nullptr);
		ServerFriends.VSplitMid(&Name, &Clan, 4);
		static CLineInputBuffered<MAX_NAME_LENGTH> s_NameInput;
		static CLineInputBuffered<MAX_CLAN_LENGTH> s_ClanInput;
		s_NameInput.SetEmptyText(Localize("Name"));
		s_ClanInput.SetEmptyText(Localize("Clan"));
		Ui()->DoEditBox(&s_NameInput, &Name, 11, IGraphics::CORNER_ALL, {}, &s_BrowserCard);
		Ui()->DoEditBox(&s_ClanInput, &Clan, 11, IGraphics::CORNER_ALL, {}, &s_BrowserCard);
		static CButtonContainer s_AddButton;
		if(DoButton_Menu(&s_AddButton, s_NameInput.IsEmpty() && !s_ClanInput.IsEmpty() ? Localize("Add clan") : Localize("Add friend"), 0, &Button, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard) && (!s_NameInput.IsEmpty() || !s_ClanInput.IsEmpty()))
		{
			GameClient()->Friends()->AddFriend(s_NameInput.GetString(), s_ClanInput.GetString());
			s_NameInput.Clear();
			s_ClanInput.Clear();
			FriendlistOnUpdate();
			Client()->ServerBrowserUpdate();
		}
	}
}

void CMenus::FriendlistOnUpdate()
{
	// TODO: friends are currently updated every frame; optimize and only update friends when necessary
}

void CMenus::PopupConfirmRemoveFriend()
{
	GameClient()->Friends()->RemoveFriend(m_pRemoveFriend->FriendState() == IFriends::FRIEND_PLAYER ? m_pRemoveFriend->Name() : "", m_pRemoveFriend->Clan());
	FriendlistOnUpdate();
	Client()->ServerBrowserUpdate();
	m_pRemoveFriend = nullptr;
}

enum
{
	UI_TOOLBOX_PAGE_FILTERS = 0,
	UI_TOOLBOX_PAGE_INFO,
	UI_TOOLBOX_PAGE_FRIENDS,
	NUM_UI_TOOLBOX_PAGES,
};

void CMenus::RenderServerbrowserTabBar(CUIRect TabBar)
{
	CUIRect FilterTabButton, InfoTabButton, FriendsTabButton;
	TabBar.VSplitLeft(TabBar.w / 3.0f, &FilterTabButton, &TabBar);
	TabBar.VSplitMid(&InfoTabButton, &FriendsTabButton);

	TabBar.Draw(s_BrowserTheme.m_Panel, 0, 0);
	if(!Ui()->IsPopupOpen() && Ui()->ConsumeHotkey(CUi::HOTKEY_TAB))
	{
		const int Direction = Input()->ShiftIsPressed() ? -1 : 1;
		g_Config.m_UiToolboxPage = (g_Config.m_UiToolboxPage + NUM_UI_TOOLBOX_PAGES + Direction) % NUM_UI_TOOLBOX_PAGES;
	}

	static CButtonContainer s_FilterTabButton;
	if(EroBrowserStyle::Tab(Ui(), &s_FilterTabButton, Localize("Filters"), g_Config.m_UiToolboxPage == UI_TOOLBOX_PAGE_FILTERS, &FilterTabButton, s_BrowserTheme, 11.f))
	{
		g_Config.m_UiToolboxPage = UI_TOOLBOX_PAGE_FILTERS;
	}
	GameClient()->m_Tooltips.DoToolTip(&s_FilterTabButton, &FilterTabButton, Localize("Server filter"));

	static CButtonContainer s_InfoTabButton;
	if(EroBrowserStyle::Tab(Ui(), &s_InfoTabButton, Localize("Information"), g_Config.m_UiToolboxPage == UI_TOOLBOX_PAGE_INFO, &InfoTabButton, s_BrowserTheme, 11.f))
	{
		g_Config.m_UiToolboxPage = UI_TOOLBOX_PAGE_INFO;
	}
	GameClient()->m_Tooltips.DoToolTip(&s_InfoTabButton, &InfoTabButton, Localize("Server info"));

	static CButtonContainer s_FriendsTabButton;
	if(EroBrowserStyle::Tab(Ui(), &s_FriendsTabButton, Localize("Friends"), g_Config.m_UiToolboxPage == UI_TOOLBOX_PAGE_FRIENDS, &FriendsTabButton, s_BrowserTheme, 11.f))
	{
		g_Config.m_UiToolboxPage = UI_TOOLBOX_PAGE_FRIENDS;
	}
	GameClient()->m_Tooltips.DoToolTip(&s_FriendsTabButton, &FriendsTabButton, Localize("Friends"));

	TextRender()->SetRenderFlags(0);
	TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
}

void CMenus::RenderServerbrowserToolBox(CUIRect ToolBox)
{
	ToolBox.Draw(s_BrowserTheme.m_Panel, IGraphics::CORNER_B, 4.0f);

	switch(g_Config.m_UiToolboxPage)
	{
	case UI_TOOLBOX_PAGE_FILTERS:
		RenderServerbrowserFilters(ToolBox);
		return;
	case UI_TOOLBOX_PAGE_INFO:
		RenderServerbrowserInfo(ToolBox);
		return;
	case UI_TOOLBOX_PAGE_FRIENDS:
		RenderServerbrowserFriends(ToolBox);
		return;
	default:
		dbg_assert_failed("ui_toolbox_page invalid");
	}
}

void CMenus::RenderServerbrowser(CUIRect MainView)
{
	UpdateCommunityCache(false);

	switch(g_Config.m_UiPage)
	{
	case PAGE_INTERNET:
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_BROWSER_INTERNET);
		break;
	case PAGE_LAN:
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_BROWSER_LAN);
		if(m_ForceRefreshLanPage)
		{
			RefreshBrowserTab(true);
			m_ForceRefreshLanPage = false;
		}
		break;
	case PAGE_FAVORITES:
		GameClient()->m_MenuBackground.ChangePosition(CMenuBackground::POS_BROWSER_FAVORITES);
		break;
	case PAGE_FAVORITE_COMMUNITY_1:
	case PAGE_FAVORITE_COMMUNITY_2:
	case PAGE_FAVORITE_COMMUNITY_3:
	case PAGE_FAVORITE_COMMUNITY_4:
	case PAGE_FAVORITE_COMMUNITY_5:
		GameClient()->m_MenuBackground.ChangePosition(g_Config.m_UiPage - PAGE_FAVORITE_COMMUNITY_1 + CMenuBackground::POS_BROWSER_CUSTOM0);
		break;
	default:
		dbg_assert_failed("ui_page invalid for RenderServerbrowser: %d", g_Config.m_UiPage);
	}

	CUIRect ServerList, StatusBox, ToolBox, TabBar;
	if(!BrowserPrefs.m_Loaded)
	{
		BrowserPrefs.Load(Storage());
		Client()->ServerBrowserUpdate();
	}
	const auto SavedOutline = TextRender()->GetTextOutlineColor();
	TextRender()->TextOutlineColor(0, 0, 0, 0);
	const auto Theme = EroBrowserStyle::Palette();
	s_BrowserTheme = Theme;
	s_BrowserCard = EroThemes::Blend(Theme.m_Panel, Theme.m_Text, .065f);
	s_aTagColors[0] = s_BrowserTheme.m_Accent;
	MainView.Draw(Theme.m_Back, IGraphics::CORNER_B, 10.0f);
	MainView.Margin(6.f, &MainView);
	static bool Expanded = false;
	static CButtonContainer Keys[6];
	static float Hover[6]{};
	float PanelStep = g_Config.m_EroTransitions ? std::clamp(Client()->RenderFrameTime() / EroMotion::Duration(.13f), 0.f, 1.f) : 1.f;
	auto ButtonPlus = [&](CUIRect R, int I, const char *Label, bool Selected) {
		R.Margin(2, &R);
		bool Hot = Ui()->MouseHovered(&R);
		Hover[I] += std::clamp((Hot ? 1.f : 0.f) - Hover[I], -PanelStep, PanelStep);
		if(Ui()->ActiveItem() == &Keys[I])
			R.Margin(1, &R);
		static float Toggle[6]{};
		Toggle[I] += std::clamp((Selected ? 1.f : 0.f) - Toggle[I], -PanelStep, PanelStep);
		auto Surface = EroThemes::Blend(Theme.m_Panel, Theme.m_Text, .05f + .07f * Toggle[I] + Hover[I] * .05f);
		R.Draw(Surface, IGraphics::CORNER_ALL, 5);
		auto Ink = TextRender()->GetTextColor();
		TextRender()->TextColor(EroThemes::Readable(Theme.m_Text, Surface));
		Ui()->DoLabel(&R, Label, 11, TEXTALIGN_MC);
		TextRender()->TextColor(Ink);
		return Ui()->DoButtonLogic(&Keys[I], 0, &R, BUTTONFLAG_LEFT);
	};
	CUIRect Strip, PanelSlot, Actions, Toolbar, B, QuickExclude;
	static bool More = false;
	MainView.HSplitTop(32, &Toolbar, &MainView);
	Toolbar.VSplitRight(36, &Toolbar, &B);
	if(ButtonPlus(B, 5, g_Config.m_BrExcludeString[0] ? "… •" : "…", More))
		More = !More;
	GameClient()->m_Tooltips.DoToolTip(&Keys[5], &B, Localize("Exclusions, reset and browser options"));
	if(Input()->KeyPress(KEY_X) && Input()->ShiftIsPressed() && Input()->ModifierIsPressed() && !Ui()->IsPopupOpen())
		More = true;
	if(g_EroBrowserStyle)
		BrowserPrefs.Observe(ServerBrowser(), Favorites());
	static CButtonContainer s_Style, s_Recent, s_Options, s_Category, s_Reset, s_Info;
	auto ToolbarButton = [&](CButtonContainer *pId, const char *pTitle, bool Active, const CUIRect *pArea) {
		CUIRect Inner;
		pArea->Margin(2, &Inner);
		return DoButton_Menu(pId, pTitle, Active, &Inner, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 5, 0,
			s_BrowserCard);
	};
	if(More)
	{
		MainView.HSplitTop(30, &Strip, &MainView);
		Strip.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 6);
		Strip.VSplitRight(Strip.w - 140, &Strip, &Actions);
		Strip.VSplitRight(83, &Strip, &PanelSlot);
		if(ButtonPlus(PanelSlot, 0, "Connect+", Expanded))
			Expanded = !Expanded;
		Strip.VSplitRight(49, &Strip, &PanelSlot);
		if(ButtonPlus(PanelSlot, 1, "KoG", EroConnect::Kog))
		{
			EroConnect::Kog = !EroConnect::Kog;
			Client()->ServerBrowserUpdate();
		}
		auto Ink = TextRender()->GetTextColor();
		if(Expanded)
		{
			MainView.HSplitTop(42, &Strip, &MainView);
			Strip.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 5);
			Strip.VSplitLeft(145, &PanelSlot, &Strip);
			if(ButtonPlus(PanelSlot, 3, g_Config.m_EroReconnect ? Localize("Retry: on") : Localize("Retry: off"), g_Config.m_EroReconnect))
				g_Config.m_EroReconnect ^= 1;
			Strip.VSplitRight(95, &Strip, &PanelSlot);
			if(ButtonPlus(PanelSlot, 4, g_Config.m_EroConnectSounds ? Localize("Sound on") : Localize("Sound off"), g_Config.m_EroConnectSounds))
				g_Config.m_EroConnectSounds ^= 1;
			auto Slider = [&](CUIRect R, int &Value, int Max, const char *Format) {
				R.VMargin(10, &R);
				CUIRect L;
				R.HSplitTop(20, &L, &R);
				char Buf[64];
				str_format(Buf, sizeof(Buf), Format, Value);
				TextRender()->TextColor(EroThemes::Readable(Theme.m_Text, Theme.m_Panel));
				Ui()->DoLabel(&L, Buf, 11, TEXTALIGN_ML);
				TextRender()->TextColor(Ink);
				CUIRect Track;
				R.VMargin(5, &Track);
				bool Hot = Ui()->MouseHovered(&R);
				if(Hot)
				{
					Ui()->SetHotItem(&Value);
					if(Ui()->MouseButtonClicked(0))
						Ui()->SetActiveItem(&Value);
				}
				if(Ui()->CheckActiveItem(&Value))
				{
					if(!Ui()->MouseButton(0))
						Ui()->SetActiveItem(nullptr);
					else
						Value = 1 + round_to_int((Max - 1) * std::clamp((Ui()->MouseX() - Track.x) / Track.w, 0.f, 1.f));
				}
				static float Positions[2] = {-1, -1};
				auto &Position = Positions[Max == 60 ? 0 : 1];
				float Target = float(Value - 1) / (Max - 1);
				Position = Position < 0 ? Target : Position + std::clamp(Target - Position, -PanelStep, PanelStep);
				Track.HMargin((Track.h - 4) / 2, &Track);
				Track.Draw(Theme.m_Text.WithAlpha(.16f), IGraphics::CORNER_ALL, 2);
				Track.w *= Position;
				if(Track.w > 0)
					Track.Draw(Theme.m_Accent, IGraphics::CORNER_ALL, std::min(2.f, Track.w / 2));
				CUIRect{Track.x + Track.w - 5, Track.y - 3, 10, 10}.Draw(Hot ? Theme.m_Text : Theme.m_Accent, IGraphics::CORNER_ALL, 5);
			};
			Strip.VSplitMid(&Strip, &PanelSlot);
			Slider(Strip, g_Config.m_EroRetryDelay, 60, Localize("Delay: %d s"));
			Slider(PanelSlot, g_Config.m_EroRetryLimit, 10, Localize("Attempts: %d"));
		}
		MainView.HSplitTop(4, nullptr, &MainView);
		Actions.VSplitRight(68, &Actions, &B);
		if(ToolbarButton(&s_Style, g_EroBrowserStyle ? "Ero" : "Classic", g_EroBrowserStyle, &B))
		{
			g_EroBrowserStyle = !g_EroBrowserStyle;
			BrowserPrefs.Save(Storage());
			Client()->ServerBrowserUpdate();
		}
		Actions.VSplitRight(76, &Actions, &B);
		static SPopupMenuId s_RecentPopup;
		if(ToolbarButton(&s_Recent, Localize("Recent"), 0, &B))
		{
			Ui()->DoPopupMenu(&s_RecentPopup, B.x - 174, B.y + B.h, 250, std::max(28.f, 22.f * BrowserPrefs.m_Recent.size() + 8.f), this,
				[](void *pContext, CUIRect Box, bool Active) {
					auto *pMenus = static_cast<CMenus *>(pContext);
					static CButtonContainer s_aEntries[10];
					Box.Margin(4, &Box);
					if(BrowserPrefs.m_Recent.empty())
						pMenus->Ui()->DoLabel(&Box, Localize("No recent servers"), 11, TEXTALIGN_MC);
					for(size_t I = 0; I < BrowserPrefs.m_Recent.size(); ++I)
					{
						CUIRect Row;
						Box.HSplitTop(22, &Row, &Box);
						const auto &[Address, Name] = BrowserPrefs.m_Recent[I];
						static float Fades[10]{};
						auto *Ui = pMenus->Ui();
						float Step = g_Config.m_EroTransitions ? std::min(1.f, pMenus->Client()->RenderFrameTime() / .13f) : 1.f;
						Fades[I] += std::clamp((Active && Ui->MouseHovered(&Row) ? 1.f : 0.f) - Fades[I], -Step, Step);
						auto T = EroThemes::Current();
						Row.HMargin(1, &Row);
						auto Fill = EroThemes::Blend(T.m_Panel, T.m_Accent, .05f + .22f * Fades[I]);
						Row.Draw(Fill, IGraphics::CORNER_ALL, 4);
						auto Old = pMenus->TextRender()->GetTextColor();
						pMenus->TextRender()->TextColor(EroThemes::Readable(T.m_Text, Fill));
						CUIRect L = Row;
						L.VMargin(6, &L);
						SLabelProperties Props;
						Props.m_MaxWidth = L.w;
						Props.m_EllipsisAtEnd = true;
						Ui->DoLabel(&L, Name.empty() ? Address.c_str() : Name.c_str(), 11, TEXTALIGN_ML, Props);
						pMenus->TextRender()->TextColor(Old);
						if(Active && Ui->DoButtonLogic(&s_aEntries[I], 0, &Row, BUTTONFLAG_LEFT))
						{
							pMenus->Connect(BrowserPrefs.Destination(Address).c_str());
							return CUi::POPUP_CLOSE_CURRENT;
						}
					}
					return CUi::POPUP_KEEP_OPEN;
				});
		}
		if(g_EroBrowserStyle)
		{
			Actions.VSplitRight(74, &Actions, &B);
			static SPopupMenuId s_OptionsPopup;
			if(ToolbarButton(&s_Options, Localize("Settings"), 0, &B))
			{
				Ui()->DoPopupMenu(&s_OptionsPopup, B.x - 125, B.y + B.h, 199, 148, this,
					[](void *pContext, CUIRect Box, bool Active) {
						auto *pMenus = static_cast<CMenus *>(pContext);
						static CButtonContainer s_Notify, s_Save, s_Load, s_Slot;
						CUIRect Row;
						Box.Margin(5, &Box);
						bool Changed = false;
						Box.HSplitTop(22, &Row, &Box);
						if(Active && pMenus->Ui()->DoScrollbarOption(&BrowserPrefs.m_Good, &BrowserPrefs.m_Good, &Row, Localize("Good ping up to"), 10, BrowserPrefs.m_Medium - 1))
							Changed = true;
						Box.HSplitTop(22, &Row, &Box);
						if(Active && pMenus->Ui()->DoScrollbarOption(&BrowserPrefs.m_Medium, &BrowserPrefs.m_Medium, &Row, Localize("Moderate ping up to"), BrowserPrefs.m_Good + 1, 500))
							Changed = true;
						Box.HSplitTop(22, &Row, &Box);
						if(Active && pMenus->DoButton_Menu(&s_Notify, Localize("Favorite server alerts"), BrowserPrefs.m_Notify, &Row, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard))
						{
							BrowserPrefs.m_Notify = !BrowserPrefs.m_Notify;
							BrowserPrefs.m_LastStatus.clear();
							BrowserPrefs.m_Notice.clear();
							Changed = true;
						}
						Box.HSplitTop(22, &Row, &Box);
						const std::string Slot = std::string(Localize("Preset")) + " " + std::to_string(BrowserPrefs.m_PresetSlot + 1);
						if(Active && pMenus->DoButton_Menu(&s_Slot, Slot.c_str(), false, &Row, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard))
						{
							BrowserPrefs.m_PresetSlot = (BrowserPrefs.m_PresetSlot + 1) % 3;
							Changed = true;
						}
						Box.HSplitTop(22, &Row, &Box);
						if(Active && pMenus->DoButton_Menu(&s_Save, Localize("Save filter preset"), 0, &Row, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard))
						{
							BrowserPreset(true, pMenus->ServerBrowser());
							Changed = true;
						}
						Box.HSplitTop(22, &Row, &Box);
						if(Active && !BrowserPrefs.m_aPresets[BrowserPrefs.m_PresetSlot].empty() && pMenus->DoButton_Menu(&s_Load, Localize("Load filter preset"), 0, &Row, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard))
						{
							EroConnect::Kog = false;
							BrowserPreset(false, pMenus->ServerBrowser());
							pMenus->UpdateCommunityCache(true);
							pMenus->Client()->ServerBrowserUpdate();
							Changed = true;
						}
						if(Changed)
							BrowserPrefs.Save(pMenus->Storage());
						return CUi::POPUP_KEEP_OPEN;
					});
			}
		}
		Actions.VSplitLeft(96, &Actions, &B);
		if(ToolbarButton(&s_Reset, Localize("Reset filter"), false, &B))
			ResetServerbrowserFilters();
		QuickExclude = Actions;
		QuickExclude.Margin(4, &QuickExclude);
	}
	if(g_EroBrowserStyle || g_Config.m_UiPage == PAGE_INTERNET || g_Config.m_UiPage == PAGE_FAVORITES)
	{
		Toolbar.VSplitLeft(std::clamp(Toolbar.w * .17f, 112.f, 180.f), &B, &Toolbar);
		static SPopupMenuId s_CategoryPopup;
		const bool CommunityCategory = !g_EroBrowserCategory.empty() && g_EroBrowserCategory.front() == '@';
		const auto *pCommunity = CommunityCategory ? ServerBrowser()->Community(g_EroBrowserCategory.c_str() + 1) : nullptr;
		const char *pCaption = EroConnect::Kog ? "KoG" : !g_EroBrowserStyle || g_EroBrowserCategory.empty() ? Localize("Communities") :
							 pCommunity                           ? pCommunity->Name() :
												Localize(g_EroBrowserCategory.c_str());
		CUIRect Drop, Caption;
		B.Margin(2, &B);
		B.Draw(s_BrowserCard, IGraphics::CORNER_ALL, 4);
		B.VMargin(8, &Caption);
		Caption.VSplitRight(15, &Caption, &Drop);
		Ui()->DoLabel(&Caption, pCaption, 13, TEXTALIGN_ML);
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		Ui()->DoLabel(&Drop, FontIcon::CHEVRON_DOWN, 10, TEXTALIGN_MC);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		if(Ui()->DoButtonLogic(&s_Category, 0, &B, BUTTONFLAG_LEFT))
		{
			Ui()->DoPopupMenu(&s_CategoryPopup, B.x, B.y + B.h, 240, g_EroBrowserStyle ? 330 : 110, this,
				[](void *pContext, CUIRect Box, bool Active) {
					auto *pMenus = static_cast<CMenus *>(pContext);
					static CScrollRegion s_Scroll;
					static CButtonContainer s_aIds[64];
					Box.Margin(4, &Box);
					if(g_Config.m_UiPage == PAGE_INTERNET || g_Config.m_UiPage == PAGE_FAVORITES)
					{
						static bool Manage = false;
						if(g_EroBrowserStyle)
						{
							static CButtonContainer s_Manage;
							CUIRect Mode;
							Box.HSplitTop(24, &Mode, &Box);
							if(pMenus->DoButton_Menu(&s_Manage, Manage ? Localize("Back") : Localize("Manage communities"), 0, &Mode, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard) && Active)
								Manage = !Manage;
						}
						if(Manage || !g_EroBrowserStyle)
						{
							pMenus->RenderServerbrowserCommunitiesFilter(Box);
							return CUi::POPUP_KEEP_OPEN;
						}
					}
					if(!g_EroBrowserStyle)
						return CUi::POPUP_KEEP_OPEN;
					std::vector<std::pair<std::string, std::string>> Choices = {{"", Localize("All")}};
					for(const auto &Community : pMenus->ServerBrowser()->Communities())
						if(!str_comp(Community.Id(), "ddnet") || !str_comp(Community.Id(), "kog"))
							Choices.emplace_back(std::string("@") + Community.Id(), Community.Name());
					for(const char *pType : {"Gores", "Block", "Novice", "Moderate", "Brutal", "Insane", "Dummy"})
						Choices.emplace_back(pType, Localize(pType));
					for(const auto &Community : pMenus->ServerBrowser()->Communities())
						for(const auto &Type : Community.Types())
							if(Choices.size() < 64 && std::none_of(Choices.begin(), Choices.end(), [&](const auto &Item) { return !str_comp_nocase(Item.first.c_str(), Type.Name()); }))
								Choices.emplace_back(Type.Name(), Localize(Type.Name()));
					static const auto Style = EroBrowserStyle::ScrollStyle();
					s_Scroll.Begin(&Box, &Style);
					bool Picked = false;
					for(size_t I = 0; I < Choices.size(); ++I)
					{
						CUIRect Row;
						Box.HSplitTop(21, &Row, &Box);
						if(s_Scroll.AddRect(Row) && Active && pMenus->DoButton_Menu(&s_aIds[I], Choices[I].second.c_str(), g_EroBrowserCategory == Choices[I].first, &Row, BUTTONFLAG_LEFT, nullptr, IGraphics::CORNER_ALL, 4, 0, s_BrowserCard))
						{
							EroConnect::Kog = false;
							g_EroBrowserCategory = Choices[I].first;
							Picked = true;
						}
					}
					s_Scroll.End();
					if(!Picked)
						return CUi::POPUP_KEEP_OPEN;
					BrowserPrefs.Save(pMenus->Storage());
					pMenus->Client()->ServerBrowserUpdate();
					return CUi::POPUP_CLOSE_CURRENT;
				});
		}
		if(time_get_nanoseconds() < BrowserPrefs.m_NoticeEnd && !BrowserPrefs.m_Notice.empty())
		{
			SLabelProperties Props;
			CUIRect Notice;
			MainView.HSplitTop(16, &Notice, &MainView);
			Props.m_MaxWidth = Notice.w;
			Props.m_EllipsisAtEnd = true;
			Ui()->DoLabel(&Notice, BrowserPrefs.m_Notice.c_str(), 10, TEXTALIGN_MC, Props);
		}
	}
	Toolbar.VSplitRight(86, &Toolbar, &B);
	B.HMargin(2, &B);
	if(ToolbarButton(&s_Info, Localize("Filters"), false, &B))
	{
		BrowserPrefs.m_Hide = !BrowserPrefs.m_Hide && g_Config.m_UiToolboxPage == UI_TOOLBOX_PAGE_FILTERS;
		g_Config.m_UiToolboxPage = UI_TOOLBOX_PAGE_FILTERS;
		BrowserPrefs.Save(Storage());
	}
	CUIRect QuickSearch;
	Toolbar.Margin(2, &QuickSearch);
	QuickSearch.Draw(s_BrowserCard, IGraphics::CORNER_ALL, 4);
	QuickSearch.VSplitLeft(8, nullptr, &QuickSearch);
	// render quick search
	{
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
		Ui()->DoLabel(&QuickSearch, FontIcon::MAGNIFYING_GLASS, 16.0f, TEXTALIGN_ML);
		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		QuickSearch.VSplitLeft(16.f, nullptr, &QuickSearch);
		QuickSearch.VSplitLeft(5.0f, nullptr, &QuickSearch);

		static CLineInput Normal(g_Config.m_BrFilterString, sizeof(g_Config.m_BrFilterString));
		static CLineInput KogInput(EroConnect::KogQuery, sizeof(EroConnect::KogQuery));
		auto &s_FilterInput = EroConnect::Kog ? KogInput : Normal;
		static char s_aTooltipText[64];
		str_format(s_aTooltipText, sizeof(s_aTooltipText), "%s: \"solo; nameless tee; kobra 2\"", Localize("Example of usage"));
		GameClient()->m_Tooltips.DoToolTip(&s_FilterInput, &QuickSearch, s_aTooltipText);
		if(!Ui()->IsPopupOpen() && Input()->KeyPress(KEY_F) && Input()->ModifierIsPressed())
		{
			Ui()->SetActiveItem(&s_FilterInput);
			s_FilterInput.SelectAll();
		}
		s_FilterInput.SetEmptyText(Localize("Find server or map"));
		if(EroBrowserStyle::Field(Ui(), &s_FilterInput, QuickSearch, 12.0f, s_BrowserCard))
			Client()->ServerBrowserUpdate();
	}

	// render quick exclude
	if(More)
	{
		TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		TextRender()->SetRenderFlags(ETextRenderFlags::TEXT_RENDER_FLAG_ONLY_ADVANCE_WIDTH | ETextRenderFlags::TEXT_RENDER_FLAG_NO_X_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_Y_BEARING | ETextRenderFlags::TEXT_RENDER_FLAG_NO_PIXEL_ALIGNMENT | ETextRenderFlags::TEXT_RENDER_FLAG_NO_OVERSIZE);
		Ui()->DoLabel(&QuickExclude, FontIcon::BAN, 16.0f, TEXTALIGN_ML);
		TextRender()->SetRenderFlags(0);
		TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		QuickExclude.VSplitLeft(16.f, nullptr, &QuickExclude);
		QuickExclude.VSplitLeft(5.0f, nullptr, &QuickExclude);

		static CLineInput s_ExcludeInput(g_Config.m_BrExcludeString, sizeof(g_Config.m_BrExcludeString));
		static char s_aTooltipText[64];
		str_format(s_aTooltipText, sizeof(s_aTooltipText), "%s: \"CHN; [A]\"", Localize("Example of usage"));
		GameClient()->m_Tooltips.DoToolTip(&s_ExcludeInput, &QuickExclude, s_aTooltipText);
		if(!Ui()->IsPopupOpen() && Input()->KeyPress(KEY_X) && Input()->ShiftIsPressed() && Input()->ModifierIsPressed())
		{
			Ui()->SetActiveItem(&s_ExcludeInput);
			s_ExcludeInput.SelectAll();
		}
		s_ExcludeInput.SetEmptyText(Localize("Exclude"));
		if(EroBrowserStyle::Field(Ui(), &s_ExcludeInput, QuickExclude, 12.0f, s_BrowserCard))
			Client()->ServerBrowserUpdate();
	}

	MainView.HSplitTop(6, nullptr, &MainView);
	MainView.HSplitBottom(41, &MainView, &StatusBox);
	if(EroFriends::Reveal)
	{
		BrowserPrefs.m_Hide = false;
		EroFriends::Reveal = false;
	}
	const bool PanelVisible = !BrowserPrefs.m_Hide;
	MainView.VSplitRight(PanelVisible ? (g_Config.m_UiToolboxPage == UI_TOOLBOX_PAGE_FRIENDS ? std::clamp(MainView.w * .34f, 245.f, 355.f) : std::clamp(MainView.w * .23f, 218.f, 300.f)) : 0.f, &ServerList, &ToolBox);
	ServerList.VSplitRight(5.0f, &ServerList, nullptr);

	ToolBox.HSplitTop(30, &TabBar, &ToolBox);
	if(PanelVisible)
		RenderServerbrowserTabBar(TabBar);
	bool WasListboxItemActivated;
	RenderServerbrowserServerList(ServerList, WasListboxItemActivated);
	static EroBrowserStyle::CPageFade s_ListFade;
	s_ListFade.Draw(ServerList, unsigned(g_Config.m_UiPage) + 1);
	RenderServerbrowserStatusBox(StatusBox, WasListboxItemActivated);

	static EroBrowserStyle::CPageFade s_ToolFade;
	if(PanelVisible)
	{
		RenderServerbrowserToolBox(ToolBox);
		unsigned Key = unsigned(g_Config.m_UiToolboxPage) + 1;
		if(g_Config.m_UiToolboxPage == UI_TOOLBOX_PAGE_INFO)
			Key += str_quickhash(g_Config.m_UiServerAddress);
		s_ToolFade.Draw(ToolBox, Key);
	}
	else
		s_ToolFade.m_Key = 0;
	TextRender()->TextOutlineColor(SavedOutline);
}

template<typename F>
bool CMenus::PrintHighlighted(const char *pName, F &&PrintFn)
{
	const char *pStr = EroConnect::Query();
	char aFilterStr[sizeof(g_Config.m_BrFilterString)];
	char aFilterStrTrimmed[sizeof(g_Config.m_BrFilterString)];
	while((pStr = str_next_token(pStr, IServerBrowser::SEARCH_EXCLUDE_TOKEN, aFilterStr, sizeof(aFilterStr))))
	{
		str_copy(aFilterStrTrimmed, str_utf8_skip_whitespaces(aFilterStr));
		str_utf8_trim_right(aFilterStrTrimmed);
		// highlight the parts that matches
		const char *pFilteredStr;
		int FilterLen = str_length(aFilterStrTrimmed);
		if(aFilterStrTrimmed[0] == '"' && aFilterStrTrimmed[FilterLen - 1] == '"')
		{
			aFilterStrTrimmed[FilterLen - 1] = '\0';
			pFilteredStr = str_comp(pName, &aFilterStrTrimmed[1]) == 0 ? pName : nullptr;
			FilterLen -= 2;
		}
		else
		{
			const char *pFilteredStrEnd;
			pFilteredStr = str_utf8_find_nocase(pName, aFilterStrTrimmed, &pFilteredStrEnd);
			if(pFilteredStr != nullptr && pFilteredStrEnd != nullptr)
				FilterLen = pFilteredStrEnd - pFilteredStr;
		}
		if(pFilteredStr)
		{
			PrintFn(pFilteredStr, FilterLen);
			return true;
		}
	}
	return false;
}

CTeeRenderInfo CMenus::GetTeeRenderInfo(vec2 Size, const char *pSkinName, bool CustomSkinColors, int CustomSkinColorBody, int CustomSkinColorFeet) const
{
	CTeeRenderInfo TeeInfo;
	TeeInfo.Apply(GameClient()->m_Skins.Find(pSkinName));
	TeeInfo.ApplyColors(CustomSkinColors, CustomSkinColorBody, CustomSkinColorFeet);
	TeeInfo.m_Size = std::min(Size.x, Size.y);
	return TeeInfo;
}

void CMenus::ConchainFriendlistUpdate(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData)
{
	pfnCallback(pResult, pCallbackUserData);
	CMenus *pThis = ((CMenus *)pUserData);
	if(pResult->NumArguments() >= 1 && (pThis->Client()->State() == IClient::STATE_OFFLINE || pThis->Client()->State() == IClient::STATE_ONLINE))
	{
		pThis->FriendlistOnUpdate();
		pThis->Client()->ServerBrowserUpdate();
	}
}

void CMenus::ConchainFavoritesUpdate(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData)
{
	pfnCallback(pResult, pCallbackUserData);
	if(pResult->NumArguments() >= 1 && g_Config.m_UiPage == PAGE_FAVORITES)
		((CMenus *)pUserData)->ServerBrowser()->Refresh(IServerBrowser::TYPE_FAVORITES);
}

void CMenus::ConchainCommunitiesUpdate(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData)
{
	pfnCallback(pResult, pCallbackUserData);
	CMenus *pThis = static_cast<CMenus *>(pUserData);
	if(pResult->NumArguments() >= 1 && (g_Config.m_UiPage == PAGE_INTERNET || g_Config.m_UiPage == PAGE_FAVORITES || (g_Config.m_UiPage >= PAGE_FAVORITE_COMMUNITY_1 && g_Config.m_UiPage <= PAGE_FAVORITE_COMMUNITY_5)))
	{
		pThis->UpdateCommunityCache(true);
		pThis->Client()->ServerBrowserUpdate();
	}
}

void CMenus::ConchainUiPageUpdate(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData)
{
	pfnCallback(pResult, pCallbackUserData);
	CMenus *pThis = static_cast<CMenus *>(pUserData);
	if(pResult->NumArguments() >= 1)
	{
		if(g_Config.m_UiPage >= PAGE_FAVORITE_COMMUNITY_1 && g_Config.m_UiPage <= PAGE_FAVORITE_COMMUNITY_5 &&
			(size_t)(g_Config.m_UiPage - PAGE_FAVORITE_COMMUNITY_1) >= pThis->ServerBrowser()->FavoriteCommunities().size())
		{
			// Reset page to internet when there is no favorite community for this page.
			g_Config.m_UiPage = PAGE_INTERNET;
		}

		pThis->SetMenuPage(g_Config.m_UiPage);
	}
}

void CMenus::UpdateCommunityCache(bool Force)
{
	if(g_Config.m_UiPage >= PAGE_FAVORITE_COMMUNITY_1 && g_Config.m_UiPage <= PAGE_FAVORITE_COMMUNITY_5 &&
		(size_t)(g_Config.m_UiPage - PAGE_FAVORITE_COMMUNITY_1) >= ServerBrowser()->FavoriteCommunities().size())
	{
		// Reset page to internet when there is no favorite community for this page,
		// i.e. when favorite community is removed via console while the page is open.
		// This also updates the community cache because the page is changed.
		SetMenuPage(PAGE_INTERNET);
	}
	else
	{
		ServerBrowser()->CommunityCache().Update(Force);
	}
}
