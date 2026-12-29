#include "ero_widgets.h"
#include "ero_backgrounds.h"
#include <base/hash.h>
#include <base/secure.h>
#include <engine/http.h>
#include <sstream>
#include "ero_friends.h"
#include "ero_player_search.h"

#include "ero_experience.h"
#include "ero_storage.h"
#include "ero_browser_style.h"

#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/engine.h>
#include <engine/font_icons.h>
#include <engine/friends.h>
#include <engine/serverbrowser.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <map>
#include <string_view>
#include <unordered_map>
#include <set>
#include <string>
#include <vector>

namespace EroFriends
{
	namespace
	{
		using Key = std::pair<std::string, std::string>;
		struct Item
		{
			char Name[MAX_NAME_LENGTH], Clan[MAX_CLAN_LENGTH], Server[64];
			int64_t Time;
			Key Id() const { return {Name, Clan}; }
		};
		struct Archive
		{
			unsigned Version = 200, Count = 0, Stars = 0, Sort = 1;
			unsigned Options[6] = {0, 0, 1, 1, 0, 0};
			Item Recent[100]{}, Star[IFriends::MAX_FRIENDS]{};
		} A;
		constexpr auto File = "ero_friends_2.bin";
		std::shared_ptr<EroStorage::CWrite> Writer;
		bool Dirty = false, Rebuild = true, Invalid = false;
		double NextSave = 0, NoticeTime = -10, LastAlert = -10, LastPanel = -10;
		struct CNotice
		{
			char m_aText[512]{};
			ENotice m_Type = INFO_NOTICE;
			double m_Start = -10, m_End = -10;
			int m_Count = 1;
			EroMotion::CTrack m_Shift;
		};
		CNotice Notices[3];
		double Now() { return time_get() / (double)time_freq(); }
		void Changed()
		{
			if(!Dirty)
				NextSave = Now() + 1;
			Dirty = true;
			Rebuild = true;
		}
		void Notice(CGameClient *G, const char *Text, const char *User = "", bool Alert = false, int Sound = SOUND_CHAT_SERVER)
		{
			if(Alert && (!A.Options[0] || A.Options[5] || Now() - LastAlert < 4 || Now() - NoticeTime < 2))
				return;
			if(Alert)
				LastAlert = Now();
			if(!Notify(Text, Alert ? INFO_NOTICE : SUCCESS_NOTICE, User))
				return;
			NoticeTime = Now();
			if(A.Options[1] && !A.Options[5])
				EroExperience::Cue(G, Sound, Alert);
		}
		template<size_t N>
		bool Valid(const char (&S)[N])
		{ return !S[N - 1] && str_utf8_check(S) && !str_has_cc(S); }
		bool Check()
		{
			if(A.Version != 200 || A.Count > 100 || A.Stars > IFriends::MAX_FRIENDS || A.Sort > 2)
				return false;
			for(auto V : A.Options)
				if(V > 1)
					return false;
			std::set<Key> Unique;
			for(unsigned i = 0; i < A.Count + A.Stars; i++)
			{
				if(i == A.Count)
					Unique.clear();
				auto &R = i < A.Count ? A.Recent[i] : A.Star[i - A.Count];
				if(!Valid(R.Name) || !R.Name[0] || !Valid(R.Clan) || !Valid(R.Server) || R.Time < 0 || R.Time > 32503680000LL || !Unique.insert(R.Id()).second)
					return false;
			}
			return true;
		}
		void Store(CGameClient *G, bool Shutdown)
		{
			if(Writer)
			{
				if(!Writer->Done())
					return;
				if(!Writer->m_Ok)
				{
					Dirty = true;
					NextSave = Now() + 45;
					if(!Shutdown)
						Notify(Localize("Cannot save Ero Friends"), ERROR_NOTICE);
				}
				Writer.reset();
			}
			if(!Dirty || Invalid || (!Shutdown && Now() < NextSave))
				return;
			Writer = std::make_shared<EroStorage::CWrite>(G->Storage(), File);
			Writer->Append(A);
			Dirty = false;
			if(Shutdown)
			{
				Writer->Run();
				Dirty = !Writer->m_Ok;
				Writer.reset();
			}
			else
				G->Engine()->AddJob(Writer);
		}
		std::set<Key> Favorites;
		void SyncStars()
		{
			std::fill_n(A.Star, A.Stars, Item{});
			A.Stars = 0;
			for(auto &K : Favorites)
			{
				auto &R = A.Star[A.Stars++];
				str_copy(R.Name, K.first.c_str());
				str_copy(R.Clan, K.second.c_str());
			}
			Changed();
		}
		Key Saved(CGameClient *G, Key K)
		{
			if(g_Config.m_ClFriendsIgnoreClan)
				for(int i = 0; i < G->Friends()->NumFriends(); i++)
				{
					auto *F = G->Friends()->GetFriend(i);
					if(F->m_aName == K.first)
						return {F->m_aName, F->m_aClan};
				}
			return K;
		}
		void Star(CGameClient *G, Key K)
		{
			if(!G->Friends()->IsFriend(K.first.c_str(), K.second.c_str(), true))
				return;
			K = Saved(G, K);
			bool Added = !Favorites.erase(K);
			if(Added && Favorites.size() < IFriends::MAX_FRIENDS)
				Favorites.insert(K);
			SyncStars();
			Notice(G, Added ? Localize("Added to favorites") : Localize("Removed from favorites"), K.first.c_str(), false, SOUND_PICKUP_ARMOR);
		}
		struct Server
		{
			std::string Name, Address, Clan;
			int Players, Max, Ping;
			bool Full;
		};
		std::map<Key, std::vector<Server>> Contacts;
		struct Bucket
		{
			const Key *m_pKey;
			std::vector<Server> *m_pServers;
			size_t m_Used;
		};
		// Views and pointers refer to stable map nodes. Drop them before replacing Contacts.
		std::unordered_map<std::string_view, std::vector<Bucket>> Names;
		std::map<Key, std::pair<double, bool>> Notified;
		unsigned Seen = ~0u, Revision = ~0u;
		int Found = 0;
		void Index(CGameClient *G)
		{
			auto *B = G->ServerBrowser();
			auto *F = G->Friends();
			if(Seen != EroContactsRevision)
			{
				Names.clear();
				Contacts.clear();
				for(int i = 0; i < F->NumFriends(); i++)
				{
					auto *P = F->GetFriend(i);
					if(P->m_aName[0])
						Contacts.try_emplace(Key{P->m_aName, P->m_aClan});
				}
				for(auto &[K, V] : Contacts)
					Names[K.first].push_back({&K, &V, 0});
				for(auto It = Favorites.begin(); It != Favorites.end();)
					if(!Contacts.count(*It))
						It = Favorites.erase(It);
					else
						++It;
				if(A.Stars != Favorites.size())
					SyncStars();
				for(auto It = Notified.begin(); It != Notified.end();)
					if(!Contacts.count(It->first))
						It = Notified.erase(It);
					else
						++It;
			}
			for(int i = 0; !Contacts.empty() && i < B->NumServers(); i++)
			{
				const auto *S = B->Get(i);
				if(!S || !S->m_aAddress[0])
					continue;
				for(auto &P : S->m_vClients)
				{
					auto It = Names.find(P.m_aName);
					if(It == Names.end())
						continue;
					for(auto &Entry : It->second)
					{
						if(!g_Config.m_ClFriendsIgnoreClan && Entry.m_pKey->second != P.m_aClan)
							continue;
						auto &List = *Entry.m_pServers;
						if(Entry.m_Used == List.size())
							List.emplace_back();
						auto &Match = List[Entry.m_Used++];
						Match.Name = S->m_aName;
						Match.Address = S->m_aAddress;
						Match.Clan = P.m_aClan;
						Match.Players = S->m_NumClients;
						Match.Max = S->m_MaxClients;
						Match.Ping = S->m_LatencyIsEstimated ? -1 : S->m_Latency;
						Match.Full = Match.Max > 0 && Match.Players >= Match.Max;
					}
				}
			}
			for(auto &[Name, Entries] : Names)
				for(auto &Entry : Entries)
				{
					Entry.m_pServers->resize(Entry.m_Used);
					Entry.m_Used = 0;
				}
			Found = 0;
			const double Time = Now();
			for(auto &[K, V] : Contacts)
			{
				auto It = Notified.find(K);
				if(V.empty())
				{
					if(It != Notified.end())
						It->second.second = false;
					continue;
				}
				++Found;
				if(It == Notified.end() || (!It->second.second && Time - It->second.first > 120))
					Notice(G, Localize("Found on server"), K.first.c_str(), true);
				Notified[K] = {Time, true};
			}
			Revision = EroServersRevision;
			Seen = EroContactsRevision;
			Rebuild = true;
		}
		std::set<Key> Present, Hidden;
		std::string Address;
		void Observe(CGameClient *G)
		{
			auto *C = G->Client();
			if(C->State() != IClient::STATE_ONLINE || (!A.Options[2] && (!A.Options[0] || A.Options[5])))
			{
				Address.clear();
				Present.clear();
				Hidden.clear();
				return;
			}
			if(G->m_Snap.m_LocalClientId < 0)
				return;
			const auto &S = C->ServerInfo();
			bool First = Address.empty() || Address != S.m_aAddress;
			if(First)
			{
				Address = S.m_aAddress;
				Present.clear();
				Hidden.clear();
			}
			static std::set<Key> Current;
			Current.clear();
			const auto Stamp = time_timestamp();
			for(int i = 0; i < MAX_CLIENTS; i++)
			{
				const auto &P = G->m_aClients[i];
				if(!P.m_Active || !P.m_aName[0] || i == G->m_aLocalIds[0] || (C->DummyConnected() && i == G->m_aLocalIds[1]))
					continue;
				Key K{P.m_aName, P.m_aClan};
				bool WasHere = Present.count(K);
				if(WasHere)
					Current.insert(Present.extract(K));
				else
					Current.insert(K);
				if(!First && !WasHere && P.m_Friend)
					Notice(G, Localize("Joined this server"), P.m_aName, true);
				if(!A.Options[2] || Hidden.count(K))
					continue;
				unsigned j = 0;
				while(j < A.Count && (K.first != A.Recent[j].Name || K.second != A.Recent[j].Clan))
					++j;
				if(j < A.Count && WasHere && Stamp - A.Recent[j].Time < 60)
					continue;
				if(j == A.Count && A.Count < 100)
					++A.Count;
				for(unsigned k = std::min(j, 99u); k; k--)
					A.Recent[k] = A.Recent[k - 1];
				auto &R = A.Recent[0];
				str_copy(R.Name, P.m_aName);
				str_copy(R.Clan, P.m_aClan);
				str_copy(R.Server, S.m_aName);
				R.Time = Stamp;
				Changed();
			}
			for(auto &K : Present)
				if(!Current.count(K))
				{
					Hidden.erase(K);
					if(A.Options[2])
						for(unsigned i = 0; i < A.Count; i++)
							if(A.Recent[i].Id() == K)
							{
								A.Recent[i].Time = Stamp;
								Changed();
								break;
							}
					if(G->Friends()->IsFriend(K.first.c_str(), K.second.c_str(), true))
						Notice(G, Localize("Left this server"), K.first.c_str(), true);
				}
			Present.swap(Current);
		}
	}
	bool Indicators() { return A.Options[3]; }
	void Init(CGameClient *G)
	{
		auto *S = G->Storage();
		const char *Pending = "ero_friends_2.bin.tmp";
		bool Recover = !S->FileExists(File, IStorage::TYPE_SAVE) && S->FileExists(Pending, IStorage::TYPE_SAVE);
		auto F = S->OpenFile(Recover ? Pending : File, IOFLAG_READ, IStorage::TYPE_SAVE);
		if(!F)
		{
			Invalid = Recover || S->FileExists(File, IStorage::TYPE_SAVE);
			return;
		}
		Invalid = io_length(F) != sizeof(A) || io_read(F, &A, sizeof(A)) != sizeof(A) || !Check();
		io_close(F);
		if(Invalid)
		{
			static const Archive Empty{};
			A = Empty;
			return;
		}
		if(Recover && !EroStorage::Replace(S, Pending, File))
			Invalid = true;
		for(unsigned i = 0; i < A.Stars; i++)
			Favorites.insert(A.Star[i].Id());
	}
	void Update(CGameClient *G, bool Shutdown)
	{
		EroPresence::Update(G, Shutdown);
		static double Next = 0, Scan = 0;
		static int Ignore = -1;
		if(!Shutdown && Now() >= Next)
		{
			Next = Now() + .5;
			Observe(G);
		}
		if(!Shutdown && (LastPanel + 1 > Now() || (A.Options[0] && !A.Options[5])) && Now() >= Scan && (Revision != EroServersRevision || Seen != EroContactsRevision || Ignore != g_Config.m_ClFriendsIgnoreClan))
		{
			Scan = Now() + .75;
			Ignore = g_Config.m_ClFriendsIgnoreClan;
			Index(G);
		}
		if(Writer || Dirty)
			Store(G, Shutdown);
	}
	void Toggle(CGameClient *G, const char *Name, const char *Clan)
	{
		if(!Name[0])
			return;
		auto *F = G->Friends();
		int N = F->NumFriends();
		bool Remove = F->IsFriend(Name, Clan, true);
		if(Remove)
		{
			auto K = Saved(G, {Name, Clan});
			F->RemoveFriend(Name, Clan);
			if(N != F->NumFriends() && Favorites.erase(K))
				SyncStars();
		}
		else
			F->AddFriend(Name, Clan);
		if(N == F->NumFriends())
		{
			Notice(G, Localize("Friend list unchanged"));
			return;
		}
		G->Client()->ServerBrowserUpdate();
		Seen = ~0u;
		Notice(G, Remove ? Localize("Friend removed") : Localize("Friend added"), Name, false, Remove ? SOUND_PICKUP_HEALTH : SOUND_CHAT_SERVER);
	}
	namespace
	{
		float Phase(double Start, float Duration)
		{
			return !g_Config.m_EroTransitions ? 1.f : std::clamp(float(Now() - Start) / EroExperience::MotionSeconds(g_Config.m_EroTransitions, Duration), 0.f, 1.f);
		}
		struct Motion
		{
			float Value = 0;
			double Last = 0, Down = -10;
			float Fade(bool On, float Speed = .10f)
			{
				float D = g_Config.m_EroTransitions ? float(Now() - Last) / EroExperience::MotionSeconds(g_Config.m_EroTransitions, Speed) : 1;
				Last = Now();
				Value += std::clamp(float(On) - Value, -D, D);
				return Value;
			}
		};
		CUIRect Line(CUIRect &R, float H)
		{
			CUIRect L;
			R.HSplitTop(H, &L, &R);
			R.HSplitTop(4, nullptr, &R);
			return L;
		}
		CUIRect Cell(CUIRect R, int I, int N)
		{
			float W = (R.w + 4) / N;
			R.x += I * W;
			R.w = W - 4;
			return R;
		}
		void Label(CGameClient *G, CUIRect R, const char *S, float Size, ColorRGBA Color, int Align = TEXTALIGN_ML)
		{
			SLabelProperties Props;
			Props.m_MaxWidth = R.w;
			Props.m_StopAtEnd = true;
			auto Old = G->TextRender()->GetTextColor();
			G->TextRender()->TextColor(Color);
			G->Ui()->DoLabel(&R, S, Size, Align, Props);
			G->TextRender()->TextColor(Old);
		}
		bool Button(CGameClient *G, Motion &M, CUIRect R, const char *Text, bool Active = false, const char *Tip = nullptr, bool Icon = false, const EroThemes::Palette *pStyle = nullptr)
		{
			auto U = G->Ui();
			auto T = pStyle ? *pStyle : EroThemes::Current();
			const float Fade = M.Fade(Active || U->MouseHovered(&R), Active ? .15f : .10f);
			auto Bg = pStyle ? EroThemes::Blend(T.m_Panel, Active ? T.m_Accent : T.m_Text, .055f + (Active ? .21f : .06f) * Fade) :
					   EroThemes::Blend(T.m_Panel, T.m_Accent, .10f + .28f * Fade);
			if(U->ActiveItem() == &M)
				M.Down = Now();
			CUIRect Face;
			R.Margin(1.3f * (1 - Phase(M.Down, .08f)), &Face);
			Face.Draw(Bg, IGraphics::CORNER_ALL, 5);
			if(Icon)
				G->TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			auto Color = EroThemes::Readable(Active ? T.m_Accent : T.m_Text, Bg);
			if(Icon && !Active)
				Color.a = .48f;
			Label(G, Face, Text, Icon ? (Active ? 14 : 11) : 11, Color, TEXTALIGN_MC);
			if(Icon)
				G->TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			if(Tip)
				G->m_Tooltips.DoToolTip(&M, &R, Tip);
			return U->DoButtonLogic(&M, 0, &R, BUTTONFLAG_LEFT);
		}
		struct Context : SPopupMenuId
		{
			CGameClient *G;
			Key K;
			bool Recent;
			int PlayerId;
			double Start;
			Motion Buttons[6];
		} Menu;
		CUi::EPopupMenuFunctionResult Actions(void *P, CUIRect R, bool)
		{
			auto &C = *static_cast<Context *>(P);
			auto *G = C.G;
			auto &K = C.K;
			auto N = K.first.c_str(), L = K.second.c_str();
			bool Known = G->Friends()->IsFriend(N, L, true);
			R.y += 3 * (1 - Phase(C.Start, .14f));
			R.Margin(4, &R);
			Label(G, Line(R, 16), N, 12, ColorRGBA(1, 1, 1, 1));
			auto B = [&](int i, const char *S) { return Button(G, C.Buttons[i], Line(R, 21), S); };
			if(C.PlayerId >= 0)
			{
				auto &Player = G->m_aClients[C.PlayerId];
				if(!Player.m_Active || C.PlayerId == G->m_Snap.m_LocalClientId || str_comp(Player.m_aName, N) || str_comp(Player.m_aClan, L))
					return CUi::POPUP_CLOSE_CURRENT;
				const bool Locked = g_Config.m_ClShowChatFriends && !Known;
				if(B(0, Localize("Reply to player")))
				{
					G->m_Menus.SetActive(false);
					G->m_Chat.ReplyTo(N);
				}
				else if(B(1, Known ? Localize("Remove friend") : Localize("Add friend")))
					Toggle(G, N, L);
				else if(B(2, Locked ? Localize("Friends only") : Player.m_ChatIgnore ? Localize("Unmute player") :
												       Localize("Mute player")))
				{
					if(!Locked)
						Player.m_ChatIgnore ^= 1;
				}
				else if(B(3, Localize("Copy nickname")))
					G->Input()->SetClipboardText(N);
				else
					return CUi::POPUP_KEEP_OPEN;
				return CUi::POPUP_CLOSE_CURRENT;
			}
			if(B(0, Known ? Localize("Remove friend") : Localize("Add friend")))
				Toggle(G, N, L);
			else if(B(1, Localize("Copy name")))
				G->Input()->SetClipboardText(N);
			else if(*L && B(2, Localize("Copy clan")))
				G->Input()->SetClipboardText(L);
			else if(Known && B(3, Favorites.count(Saved(G, K)) ? Localize("Remove from favorites") : Localize("Add to favorites")))
				Star(G, K);
			else if(C.Recent && B(4, Localize("Forget meeting")))
			{
				for(unsigned i = 0; i < A.Count; i++)
					if(A.Recent[i].Id() == K)
					{
						std::move(A.Recent + i + 1, A.Recent + A.Count, A.Recent + i);
						A.Recent[--A.Count] = {};
						if(Present.count(K))
							Hidden.insert(K);
						Changed();
						break;
					}
			}
			else
				return CUi::POPUP_KEEP_OPEN;
			return CUi::POPUP_CLOSE_CURRENT;
		}
	}
	void Popup(CGameClient *G, const char *Name, const char *Clan, bool Recent, int PlayerId)
	{
		Menu.G = G;
		Menu.K = {Name, Clan};
		Menu.Start = Now();
		Menu.Recent = Recent;
		Menu.PlayerId = PlayerId;
		auto U = G->Ui();
		U->DoPopupMenu(&Menu, U->MouseX(), U->MouseY(), 172, PlayerId >= 0 ? 139 : 39 + 25 * (2 + int(*Clan != 0) + int(G->Friends()->IsFriend(Name, Clan, true)) + int(Recent)), &Menu, Actions);
	}
	void Extra(CGameClient *G, CUIRect R, const char *Name, const char *Clan)
	{
		static Motion B[3];
		R.h = 21;
		if(Button(G, B[0], Cell(R, 0, 3), FontIcon::USER, false, Localize("Copy name"), true))
			G->Input()->SetClipboardText(Name);
		if(*Clan && Button(G, B[1], Cell(R, 1, 3), "#", false, Localize("Copy clan")))
			G->Input()->SetClipboardText(Clan);
		if(G->Friends()->IsFriend(Name, Clan, true) && Button(G, B[2], Cell(R, 2, 3), FontIcon::STAR, Favorites.count(Saved(G, {Name, Clan})), Localize("Favorites"), true))
			Star(G, {Name, Clan});
	}
	bool Notify(const char *pText, ENotice Type, const char *pDetail)
	{
		const double Time = Now();
		CNotice Next;
		str_format(Next.m_aText, sizeof(Next.m_aText), "%s%s%s", pText, *pDetail ? "  ·  " : "", pDetail);
		for(auto &N : Notices)
		{
			if(Time < N.m_End && N.m_Type == Type && !str_comp(N.m_aText, Next.m_aText))
			{
				N.m_Count = std::min(N.m_Count + 1, 99);
				N.m_End = std::max(N.m_End, std::min(N.m_Start + 6, Time + 2.4));
				return false;
			}
		}
		if(Time - Notices[0].m_Start < .35 && Type <= Notices[0].m_Type)
			return false;
		Next.m_Type = Type;
		Next.m_Start = Time;
		Next.m_End = Time + (Type >= WARNING_NOTICE ? 5 : 2.8);
		Notices[2] = Notices[1];
		Notices[1] = Notices[0];
		Notices[0] = Next;
		return true;
	}

	void Toast(CGameClient *G)
	{
		const double Time = Now();
		if((Time >= Notices[0].m_End && Time >= Notices[1].m_End && Time >= Notices[2].m_End) ||
			!G->WindowFocused() || EroWidgets::Editing || G->m_Spectator.IsActive() || G->Ui()->IsPopupOpen() ||
			!G->m_Menus.CanDisplayWarning() || G->m_Scoreboard.IsActive() || G->m_Chat.IsActive())
			return;
		auto U = G->Ui();
		auto Screen = G->Graphics()->GetScreen();
		U->MapScreen();
		const auto Area = *U->Screen();
		auto T = EroBrowserStyle::Palette();
		const bool Still = g_Config.m_EroQuiet || g_Config.m_EroReduceFlash || !g_Config.m_EroTransitions;
		const bool Playing = G->Client()->State() == IClient::STATE_ONLINE && !G->m_Menus.IsActive();
		const char *apIcons[] = {FontIcon::INFO, "\uF00C", FontIcon::TRIANGLE_EXCLAMATION, FontIcon::XMARK};
		const ColorRGBA Colors[] = {T.m_Accent, ColorRGBA(0x76d6b3u), ColorRGBA(0xffb668u), ColorRGBA(0xff8299u)};
		float Offset = 0;
		for(auto &N : Notices)
		{
			if(Time >= N.m_End)
				continue;
			const float Alpha = Still ? 1.f : std::min(EroMotion::Enter(Time - N.m_Start, .16f), EroMotion::Enter(N.m_End - Time, .22f));
			const float Shift = N.m_Shift.Update(Time, Offset, Still ? 0.f : EroMotion::Duration(.17f));
			const float Width = std::min(Area.w * .46f, 366.f);
			const float Font = 11.f;
			int Lines = 1;
			G->TextRender()->TextWidth(Font, N.m_aText, -1, Width - 58, 0, {.m_pLineCount = &Lines});
			CUIRect R{Area.x + Area.w - Width - 12 + 9 * (1 - Alpha), Area.y + (Playing ? 86.f : 39.f) + Shift, Width, 28.f + 13.f * (std::clamp(Lines, 1, 3) - 1)};
			R.Draw(T.m_Panel.WithAlpha(.97f * Alpha), IGraphics::CORNER_ALL, 9);
			CUIRect Icon, Count;
			R.VSplitLeft(29, &Icon, &R);
			R.VSplitRight(29, &R, &Count);
			const auto Ink = EroThemes::Readable(T.m_Text, T.m_Panel).WithAlpha(Alpha);
			G->TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			Label(G, Icon, apIcons[N.m_Type], 13, EroThemes::Readable(Colors[N.m_Type], T.m_Panel).WithAlpha(Alpha), TEXTALIGN_MC);
			G->TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
			auto Old = G->TextRender()->GetTextColor();
			G->TextRender()->TextColor(Ink);
			U->DoLabel(&R, N.m_aText, Font, TEXTALIGN_ML, {.m_MaxWidth = R.w, .m_EllipsisAtEnd = Lines > 3, .m_EnableWidthCheck = false});
			G->TextRender()->TextColor(Old);
			if(N.m_Count > 1)
			{
				char aCount[16];
				str_format(aCount, sizeof(aCount), "×%d", N.m_Count);
				Label(G, Count, aCount, 10, Ink, TEXTALIGN_MC);
			}
			Offset += R.h + 5;
			if(Playing || g_Config.m_EroQuiet)
				break;
		}
		G->Graphics()->MapScreen(Screen);
	}
	namespace
	{
		struct Row
		{
			Key K;
			const Server *S;
			int History;
			bool Fav;
			Motion Hover, Heart, Join, More;
			Row(const Key &Id, const Server *Location, int Index, bool Favorite) : K(Id), S(Location), History(Index), Fav(Favorite) {}
		};
		std::vector<Row> Rows;
		int Tab = 0;
		void Filter(CGameClient *G, const char *Q)
		{
			Rows.clear();
			auto Match = [&](const Key &K) { return !*Q || str_utf8_find_nocase(K.first.c_str(), Q) || str_utf8_find_nocase(K.second.c_str(), Q); };
			if(Tab == 3)
			{
				for(unsigned i = 0; i < A.Count; i++)
				{
					auto K = A.Recent[i].Id();
					if(Match(K))
						Rows.emplace_back(K, nullptr, i, Favorites.count(Saved(G, K)));
				}
			}
			else
			{
				for(auto &[K, V] : Contacts)
				{
					bool Fav = Favorites.count(K);
					if(!Match(K) || (Tab == 1 && V.empty()) || (Tab == 2 && !Fav))
						continue;
					if(V.empty())
						Rows.emplace_back(K, nullptr, -1, Fav);
					for(auto &S : V)
						Rows.emplace_back(K, &S, -1, Fav);
				}
				std::stable_sort(Rows.begin(), Rows.end(), [](const Row &X, const Row &Y) {
 if((A.Options[4]||A.Sort==2)&&X.Fav!=Y.Fav)return X.Fav;
 if(A.Sort==1&&bool(X.S)!=bool(Y.S))return X.S!=nullptr;
 int C=str_utf8_comp_nocase(X.K.first.c_str(),Y.K.first.c_str());return C?C<0:X.K.second<Y.K.second; });
			}
			Rebuild = false;
		}
	}
	bool Browser(CGameClient *G, CUIRect &R, void (*Connect)(CGameClient *, const char *))
	{
		static CLineInputBuffered<64> Query;
		static Motion Tabs[2];
		static bool SavedPage = false;
		static char Last[64]{};
		static double Due = 0;
		static unsigned Generation = ~0u;
		static bool ChangedQuery = true;
		static int Page = 0;
		static Motion Paging[2];
		const auto T = EroBrowserStyle::Palette();
		auto ActionButton = [&](Motion &Id, CUIRect Rect, const char *pTitle, bool Active = false, const char *pTip = nullptr, bool Icon = false) {
			return Button(G, Id, Rect, pTitle, Active, pTip, Icon, &T);
		};
		const auto Ink = EroThemes::Readable(T.m_Text, T.m_Panel);
		const auto Field = EroThemes::Blend(T.m_Panel, T.m_Text, .065f);
		R.Margin(5, &R);
		auto Search = Line(R, 24);
		Query.SetEmptyText(Localize("Search all players by nickname"));
		EroBrowserStyle::Field(G->Ui(), &Query, Search, 11, Field);
		const char *Q = str_utf8_skip_whitespaces(Query.GetString());
		if(str_comp(Last, Q))
		{
			str_copy(Last, Q);
			Due = Now() + .15;
			ChangedQuery = true;
			Page = 0;
		}
		if(!*Q)
		{
			auto Bar = Line(R, 21);
			if(ActionButton(Tabs[0], Cell(Bar, 0, 2), Localize("Friends and clans"), !SavedPage))
				SavedPage = false;
			if(ActionButton(Tabs[1], Cell(Bar, 1, 2), Localize("Favorites and recent"), SavedPage))
				SavedPage = true;
			if(SavedPage)
				Draw(G, R, Connect);
			return SavedPage;
		}
		auto *B = G->ServerBrowser();
		if(Now() < Due)
		{
			Label(G, Line(R, 24), Localize("Searching players…"), 11, Ink);
			return true;
		}
		// Store offsets only for the current page. Never retain browser pointers across refreshes.
		static CEroPlayerSearch Results;
		constexpr int Limit = CEroPlayerSearch::LIMIT;
		static int PreviousPage = -1;
		static CScrollRegion Scroll;
		static Motion Actions[Limit][3];
		if(ChangedQuery || Generation != EroServersRevision || Page != PreviousPage)
		{
			Generation = EroServersRevision;
			ChangedQuery = false;
			if(Page != PreviousPage || !Page)
				Scroll.Reset();
			PreviousPage = Page;
			Results = {};
		}
		if(!Results.Advance(B, Q, Page))
		{
			Label(G, Line(R, 24), Localize("Searching players…"), 11, Ink);
			return true;
		}
		const int Count = Results.m_Count;
		if(Page && Page * Limit >= Count)
		{
			Page = 0;
			return true;
		}
		if(!Count)
		{
			Label(G, Line(R, 25), B->IsRefreshing() ? Localize("Loading servers…") : Localize("No matching players"), 12, Ink);
			Label(G, Line(R, 20), Localize("Only published server rosters are searched."), 10, Ink);
			return true;
		}
		char Buffer[256];
		str_format(Buffer, sizeof(Buffer), "%d  ·  %s", Count, Localize("A match in the browser does not verify identity."));
		Label(G, Line(R, 16), Buffer, 10, Ink);
		if(Count > Limit)
		{
			auto Bar = Line(R, 19);
			str_format(Buffer, sizeof(Buffer), "%d / %d", Page + 1, (Count + Limit - 1) / Limit);
			Label(G, Cell(Bar, 1, 3), Buffer, 11, Ink, TEXTALIGN_MC);
			if(Page && ActionButton(Paging[0], Cell(Bar, 0, 3), "<"))
				--Page;
			if((Page + 1) * Limit < Count && ActionButton(Paging[1], Cell(Bar, 2, 3), ">"))
				++Page;
			if(Page != PreviousPage)
				return true;
		}
		static const auto Params = EroBrowserStyle::ScrollStyle();
		Scroll.Begin(&R, &Params);
		R.h = 4000;
		for(int n = 0; n < std::min(Limit, Count - Page * Limit); n++)
		{
			auto Card = Line(R, 74);
			if(!Scroll.AddRect(Card))
				continue;
			const auto &Hit = Results.m_aMatches[n];
			const auto *S = B->Get(Hit.m_Server);
			if(!S || (size_t)Hit.m_Player >= S->m_vClients.size())
				continue;
			const auto &P = S->m_vClients[Hit.m_Player];
			Card.Draw(Field, IGraphics::CORNER_ALL, 4);
			Card.Margin(4, &Card);
			str_format(Buffer, sizeof(Buffer), "%s   %s", P.m_aName, P.m_aClan);
			Label(G, Line(Card, 13), Buffer, 12, Ink);
			Label(G, Line(Card, 11), S->m_aName, 10, Ink);
			char Ping[32] = "—";
			if(!S->m_LatencyIsEstimated && S->m_Latency >= 0 && S->m_Latency < 999)
				str_format(Ping, sizeof(Ping), "%d ms", S->m_Latency);
			str_format(Buffer, sizeof(Buffer), "%d/%d  ·  %s  ·  %s", S->m_NumClients, S->m_MaxClients, Ping, S->m_aMap);
			Label(G, Line(Card, 11), Buffer, 10, Ink);
			bool Known = G->Friends()->IsFriend(P.m_aName, P.m_aClan, true);
			if(ActionButton(Actions[n][1], Cell(Card, 1, 3), Known ? Localize("Remove") : Localize("Add friend"), Known))
				Toggle(G, P.m_aName, P.m_aClan);
			if(ActionButton(Actions[n][2], Cell(Card, 2, 3), Localize("Copy name")))
				G->Input()->SetClipboardText(P.m_aName);
			if(S->m_MaxClients > 0 && S->m_NumClients >= S->m_MaxClients)
				Label(G, Cell(Card, 0, 3), Localize("Server full"), 10, Ink);
			else if(ActionButton(Actions[n][0], Cell(Card, 0, 3), Localize("Join"), true, S->m_aAddress))
			{
				Connect(G, S->m_aAddress);
				break;
			}
		}
		Scroll.End();
		return true;
	}
	void Draw(CGameClient *G, CUIRect R, void (*Connect)(CGameClient *, const char *))
	{
		LastPanel = Now();
		static Motion M[32];
		static CLineInputBuffered<64> Search;
		static CLineInputBuffered<MAX_NAME_LENGTH> Name;
		static CLineInputBuffered<MAX_CLAN_LENGTH> Clan;
		static int Mode = 0;
		static bool Confirm = false;
		static CScrollRegion Scroll;
		auto U = G->Ui();
		auto T = EroBrowserStyle::Palette();
		auto ActionButton = [&](Motion &Id, CUIRect Rect, const char *pTitle, bool Active = false, const char *pTip = nullptr, bool Icon = false) {
			return Button(G, Id, Rect, pTitle, Active, pTip, Icon, &T);
		};
		auto Base = T.m_Panel;
		auto Ink = EroThemes::Readable(T.m_Text, Base);
		auto Accent = EroThemes::Readable(T.m_Accent, Base);
		auto Field = EroThemes::Blend(Base, T.m_Text, .065f);
		auto B = [&](int Id, CUIRect L, const char *S, bool On = false, const char *Tip = nullptr) { return ActionButton(M[Id], L, S, On, Tip); };
		R.w = std::min(R.w, 900.f);
		CUIRect L = Line(R, 24), Help, Options;
		const bool Compact = R.w < 390;
		if(Compact)
		{
			L.VSplitMid(&Help, &Options, 4);
		}
		else
		{
			L.VSplitRight(100, &L, &Options);
			L.VSplitRight(4, &L, nullptr);
			L.VSplitRight(120, &L, &Help);
			Label(G, L, Localize("Find teammates in the server browser"), 12, Ink);
		}
		if(B(0, Help, Localize("How to use"), Mode == 1))
			Mode = Mode == 1 ? 0 : 1;
		if(B(1, Options, Localize("Settings"), Mode == 2))
			Mode = Mode == 2 ? 0 : 2;
		if(Invalid)
			Label(G, Line(R, 16), Localize("Invalid local history. DDNet friends are safe."), 11, Accent);
		if(Mode == 1)
		{
			for(auto S : {Localize("Click a name to copy it, add a friend or remove one."), Localize("A match in the browser does not verify identity."), Localize("Each matching server has its own Join button."), Localize("Scoreboard cursor: toggle_scoreboard_cursor"), Localize("Recent players are stored locally. Disable recording in Settings."), Localize("History and markers start on. Alerts are off. Alerts reuse browser results.")})
				Label(G, Line(R, 17), S, 11, Ink);
		}
		if(Mode == 2)
		{
			const char *Labels[] = {Localize("Friend alerts"), Localize("Friend sounds"), Localize("Record meetings"), Localize("Scoreboard markers"), Localize("Pin favorites"), Localize("Do not disturb")};
			for(int i = 0; i < 6; i++)
			{
				if(i % 3 == 0)
					L = Line(R, 24);
				char Txt[128];
				str_format(Txt, sizeof(Txt), "%s  %s", A.Options[i] ? "+" : "–", Labels[i]);
				if(B(i + 2, Cell(L, i % 3, 3), Txt, A.Options[i]))
				{
					A.Options[i] ^= 1;
					Changed();
				}
			}
		}
		L = Line(R, 23);
		CUIRect Add, Sort;
		if(Compact)
			Line(R, 24).VSplitMid(&Sort, &Add, 4);
		else
		{
			L.VSplitRight(110, &L, &Add);
			L.VSplitRight(4, &L, nullptr);
			L.VSplitRight(146, &L, &Sort);
			L.VSplitRight(4, &L, nullptr);
		}
		Search.SetEmptyText(Localize("Search name or clan"));
		U->DoEditBox(&Search, &L, 12, IGraphics::CORNER_ALL, {}, &Field);
		const char *Orders[] = {Localize("A to Z"), Localize("Found first"), Localize("Favorites first")};
		if(Tab != 3)
		{
			if(B(8, Sort, Orders[A.Sort], false, Localize("Change default order")))
			{
				A.Sort = (A.Sort + 1) % 3;
				Changed();
			}
		}
		else if(B(9, Sort, Localize("Clear history")))
			Confirm = !Confirm;
		if(B(10, Add, Localize("Add friend"), Mode == 3, Localize("Save the name and clan locally.")))
			Mode = Mode == 3 ? 0 : 3;
		if(Mode == 3)
		{
			L = Line(R, 22);
			auto N = Cell(L, 0, 3), C = Cell(L, 1, 3);
			Name.SetEmptyText(Localize("Name"));
			Clan.SetEmptyText(Localize("Clan"));
			U->DoEditBox(&Name, &N, 12, IGraphics::CORNER_ALL, {}, &Field);
			U->DoEditBox(&Clan, &C, 12, IGraphics::CORNER_ALL, {}, &Field);
			if(B(11, Cell(L, 2, 3), Localize("Save"), true))
			{
				auto n = Name.GetString(), c = Clan.GetString();
				if(!*str_utf8_skip_whitespaces(n))
					Notice(G, Localize("Enter a name"));
				else if(G->Friends()->IsFriend(n, c, true))
					Notice(G, Localize("Already a friend"), n);
				else
				{
					Toggle(G, n, c);
					if(G->Friends()->IsFriend(n, c, true))
					{
						Name.Clear();
						Clan.Clear();
						Search.Clear();
						Mode = 0;
						Tab = 0;
						Rebuild = true;
					}
				}
			}
		}
		char All[80], Matches[80];
		str_format(All, sizeof(All), "%s  %d", Localize("All friends"), (int)Contacts.size());
		str_format(Matches, sizeof(Matches), "%s  %d", Localize("Found"), Found);
		const char *Tabs[] = {All, Matches, Localize("Favorites"), Localize("Recent players")};
		const char *Tips[] = {Localize("Saved DDNet players"), Localize("A match in the browser does not verify identity."), Localize("Star friends for quick access."), Localize("Players you met on a server.")};
		L = Line(R, 22);
		bool Reset = false;
		for(int i = 0; i < 4; i++)
			if(B(12 + i, Cell(L, i, 4), Tabs[i], Tab == i, Tips[i]))
			{
				Tab = i;
				Rebuild = Reset = true;
				Confirm = false;
			}
		if(Confirm && Tab == 3)
		{
			L = Line(R, 23);
			Label(G, Cell(L, 0, 3), Localize("Clear history?"), 11, Ink);
			if(B(16, Cell(L, 1, 3), Localize("Confirm")))
			{
				Hidden = Present;
				std::fill_n(A.Recent, 100, Item{});
				A.Count = 0;
				Confirm = false;
				Changed();
			}
			if(B(17, Cell(L, 2, 3), Localize("Cancel")))
				Confirm = false;
		}
		static std::string Previous;
		if(Previous != Search.GetString())
		{
			Previous = Search.GetString();
			Reset = Rebuild = true;
		}
		if(Rebuild)
			Filter(G, Previous.c_str());
		if(Rows.empty())
		{
			Label(G, Line(R, 38), Localize("No matching players"), 12, Ink, TEXTALIGN_MC);
			return;
		}
		static const auto Params = EroBrowserStyle::ScrollStyle();
		Scroll.Begin(&R, &Params);
		R.h = 1000000;
		for(auto &X : Rows)
		{
			auto Card = Line(R, 39);
			if(!Scroll.AddRect(Card, Reset && &X == &Rows.front()))
				continue;
			auto N = X.K.first.c_str(), C = X.K.second.c_str();
			bool Known = Tab != 3 || G->Friends()->IsFriend(N, C, true);
			Card.Draw(EroThemes::Blend(Base, Ink, .04f + .05f * X.Hover.Fade(U->MouseHovered(&Card))), IGraphics::CORNER_ALL, 7);
			Card.Margin(3, &Card);
			CUIRect StarBox, More, Action, Info;
			Card.VSplitLeft(23, &StarBox, &Card);
			Card.VSplitLeft(7, nullptr, &Card);
			Card.VSplitRight(26, &Card, &More);
			Card.VSplitRight(5, &Card, nullptr);
			Card.VSplitRight(!X.S && Known ? 0.f : std::min(105.f, Card.w * .4f), &Info, &Action);
			Info.VSplitRight(5, &Info, nullptr);
			if(Known && ActionButton(X.Heart, StarBox, FontIcon::STAR, X.Fav, Localize("Favorites"), true))
				Star(G, X.K);
			if(ActionButton(X.More, More, "...") || U->DoButtonLogic(&X.Hover, 0, &Info, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT))
				Popup(G, N, C, Tab == 3);
			char Title[256], Sub[384]{}, Ping[32]{};
			auto S = X.S;
			str_format(Title, sizeof(Title), "%s  %s", N, S ? S->Clan.c_str() : C);
			auto Top = Line(Info, 15);
			if(EroPresence::Available && S && EroPresence::Global() >= 0 && G->Client()->State() == IClient::STATE_ONLINE && S->Address == G->Client()->ServerInfo().m_aAddress)
			{
				int Found = -1;
				for(int i = 0; i < MAX_CLIENTS; ++i)
				{
					const auto &Player = G->m_aClients[i];
					if(Player.m_Active && !str_comp(Player.m_aName, N) && S->Clan == Player.m_aClan)
					{
						if(Found != -1)
						{
							Found = -1;
							break;
						}
						Found = i;
					}
				}
				if(EroPresence::Mark(Found))
				{
					EroBg::DrawLogo(G->Graphics(), Top.x + 6, Top.y, 12);
					Top.VSplitLeft(15, nullptr, &Top);
				}
			}
			if(S)
			{
				if(S->Ping >= 0 && S->Ping < 999)
					str_format(Ping, sizeof(Ping), "  ·  %d ms", S->Ping);
				str_format(Sub, sizeof(Sub), "%s  ·  %d/%d%s", S->Address.c_str(), S->Players, S->Max, Ping);
				CUIRect Host;
				Top.VSplitLeft(Top.w * .40f, &Top, &Host);
				Label(G, Host, S->Name.c_str(), 11, Accent);
				G->m_Tooltips.DoToolTip(&X.Hover, &Host, S->Name.c_str());
				if(S->Full)
					Label(G, Action, Localize("Server full"), 11, Ink, TEXTALIGN_MC);
				else if(ActionButton(X.Join, Action, Localize("Join"), true, Localize("Connect to this matching server.")))
				{
					if(Revision != EroServersRevision || Seen != EroContactsRevision)
						Notice(G, Localize("Updating server list"));
					else
					{
						if(A.Options[1] && !A.Options[5])
							EroExperience::Cue(G, SOUND_CHAT_SERVER);
						Connect(G, S->Address.c_str());
					}
				}
			}
			else if(Tab == 3)
			{
				auto &H = A.Recent[X.History];
				char Time[40];
				str_timestamp_ex(H.Time, Time, sizeof(Time), "%Y-%m-%d %H:%M");
				str_format(Sub, sizeof(Sub), "%s  ·  %s", Time, H.Server);
				if(!Known && ActionButton(X.Join, Action, Localize("Add friend")))
					Toggle(G, N, C);
			}
			else
				str_copy(Sub, Localize("Not in browser results"));
			Label(G, Top, Title, 13, Ink);
			Label(G, Info, Sub, 10.5f, EroThemes::Blend(Ink, Base, .20f));
		}
		Scroll.End();
	}
}

namespace EroPresence
{
	static std::shared_ptr<IHttpRequest> s_Request;
	static int s_Global = -1, s_Count = -1;
	static std::string s_Query, s_Pending, s_Cached, s_Room, s_Session;
	static int64_t s_Next, s_Until, s_Refresh;
	static bool s_aMarks[MAX_CLIENTS]{};
	static std::string s_aProof[MAX_CLIENTS];

	static std::string Digest(const std::string &Value)
	{
		char aHex[SHA256_MAXSTRSIZE];
		sha256_str(sha256(Value.data(), Value.size()), aHex, sizeof(aHex));
		return aHex;
	}

	static std::string Proof(CGameClient *G, int Id)
	{
		const auto &P = G->m_aClients[Id];
		return Digest(s_Room + ":" + std::to_string(Id) + ":" + P.m_aName + '\0' + P.m_aClan);
	}

	int Global()
	{
		return Available && g_Config.m_EroPresence && time_get() < s_Until ? s_Global : -1;
	}

	int Room(const char *pAddress)
	{
		if(!Available || !g_Config.m_EroPresence || !pAddress[0])
			return -1;
		s_Query = pAddress;
		return Global() >= 0 && s_Cached == s_Query ? s_Count : -1;
	}

	bool Mark(int Id)
	{
		return Available && Id >= 0 && Id < MAX_CLIENTS && s_aMarks[Id] && Global() >= 0;
	}

	static void Receive()
	{
		s_Until = 0;
		if(s_Request->State() != EHttpState::DONE || s_Request->StatusCode() != 200)
			return;
		unsigned char *pData = nullptr;
		size_t Size = 0;
		s_Request->Result(&pData, &Size);
		if(!pData || !Size)
			return;
		std::istringstream In(std::string(reinterpret_cast<char *>(pData), Size));
		int Total, Count, Rows;
		if(!(In >> Total >> Count >> Rows) || Total < 1 || Total > 10000 || Count < 0 || Count > Total || Rows < 0 || Rows > MAX_CLIENTS || Rows > Total)
			return;
		for(auto &Key : s_aProof)
			Key.clear();
		for(int i = 0; i < Rows; ++i)
		{
			int Id;
			std::string Key;
			if(!(In >> Id >> Key) || Id < 0 || Id >= MAX_CLIENTS || Key.size() != 64 || !s_aProof[Id].empty())
				return;
			s_aProof[Id] = Key;
		}
		std::string Extra;
		if(In >> Extra)
			return;
		s_Global = Total;
		s_Count = Count;
		s_Cached = s_Pending;
		s_Until = time_get() + time_freq() * 35;
		s_Refresh = 0;
	}

	void Update(CGameClient *G, bool Shutdown)
	{
		if(!Available)
			return;
		if(Shutdown || !g_Config.m_EroPresence)
		{
			if(s_Request)
				s_Request->Abort();
			s_Request.reset();
			s_Session.clear();
			s_Until = 0;
			return;
		}
		const auto Now = time_get();
		const int Local = G->Client()->State() == IClient::STATE_ONLINE ? G->m_Snap.m_LocalClientId : -1;
		const char *pAddress = Local >= 0 ? G->Client()->ServerInfo().m_aAddress : "";
		static std::string Address;
		if(Address != pAddress)
		{
			Address = pAddress;
			s_Room = Address.empty() ? "" : Digest(Address);
			s_Until = 0;
			if(s_Request)
				s_Request->Abort();
			s_Request.reset();
		}
		if(s_Request && s_Request->Done())
		{
			Receive();
			s_Request.reset();
		}
		if(s_Until > Now && s_Refresh <= Now)
		{
			s_Refresh = Now + time_freq() / 2;
			for(int i = 0; i < MAX_CLIENTS; ++i)
				s_aMarks[i] = !s_aProof[i].empty() && G->m_aClients[i].m_Active && s_aProof[i] == Proof(G, i);
		}
		if(s_Request || Now < s_Next)
			return;
		s_Next = Now + 20 * time_freq();
		if(s_Session.empty())
		{
			char aBytes[32];
			secure_random_fill(aBytes, sizeof(aBytes));
			s_Session = Digest(std::string(aBytes, sizeof(aBytes)));
		}
		s_Pending = s_Query.empty() ? Address : s_Query;
		char aBody[512];
		str_format(aBody, sizeof(aBody), "{\"session\":\"%s\",\"room\":\"%s\",\"slot\":%d,\"proof\":\"%s\",\"query\":\"%s\"}",
			s_Session.c_str(), s_Room.c_str(), s_Room.empty() ? -1 : Local, s_Room.empty() ? "" : Proof(G, Local).c_str(), s_Pending.empty() ? "" : Digest(s_Pending).c_str());
		s_Request = HttpPostJson(Endpoint, aBody);
		s_Request->Timeout({3000, 6500, 0, 0});
		s_Request->MaxResponseSize(8192);
		G->Http()->Run(s_Request);
	}
}
