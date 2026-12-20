#include "ero_migration.h"
#include "ero_browser_style.h"
#include "ero_market_assets.h"
#include "ero_storage.h"

#include <base/fs.h>
#include <base/hash.h>
#include <base/windows.h>
#include <base/net.h>
#include <base/str.h>
#include <engine/engine.h>
#include <engine/favorites.h>
#include <engine/friends.h>
#include <engine/storage.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#if defined(CONF_FAMILY_WINDOWS)
#include <windows.h>
// The Windows COM storage interface shares its name with the engine.
#define IStorage IWindowsStorage
#include <shlobj.h>
#undef IStorage
#endif

namespace EroMigration
{
namespace
{
	namespace fs = std::filesystem;
	using std::string;
	constexpr const char *BACKUP = "ero_migration_v1.bak";
	constexpr const char *CONFIGS[] = {"settings.cfg", "settings_ddnet.cfg", "settings_tclient.cfg", "settings_bestclient.cfg"};
	enum { CONTROLS, IDENTITY, VIDEO, AUDIO, HUD, SOCIAL, ASSETS, TCLIENT_OPTIONS, GROUPS };
	struct CEntry
	{
		string Key, A, B;
	};
	struct CSetting
	{
		const char *Name;
		int Group;
		int CConfig::*Field;
		int Min, Max;
	};
	constexpr CSetting SETTINGS[] = {
		{"inp_mousesens", CONTROLS, &CConfig::m_InpMousesens, 1, 100000},
		{"cl_mouse_deadzone", CONTROLS, &CConfig::m_ClMouseDeadzone, 0, 3000},
		{"cl_mouse_followfactor", CONTROLS, &CConfig::m_ClMouseFollowfactor, 0, 200},
		{"cl_mouse_max_distance", CONTROLS, &CConfig::m_ClMouseMaxDistance, 0, 5000},
		{"cl_mouse_min_distance", CONTROLS, &CConfig::m_ClMouseMinDistance, 0, 5000},
		{"player_use_custom_color", IDENTITY, &CConfig::m_ClPlayerUseCustomColor, 0, 1},
		{"gfx_refresh_rate", VIDEO, &CConfig::m_GfxRefreshRate, 0, 10000},
		{"gfx_high_detail", VIDEO, &CConfig::m_GfxHighDetail, 0, 1},
		{"gfx_vsync", VIDEO, &CConfig::m_GfxVsync, 0, 1},
		{"gfx_fsaa_samples", VIDEO, &CConfig::m_GfxFsaaSamples, 0, 64},
		{"snd_enable", AUDIO, &CConfig::m_SndEnable, 0, 1},
		{"snd_enable_music", AUDIO, &CConfig::m_SndMusic, 0, 1},
		{"snd_game", AUDIO, &CConfig::m_SndGame, 0, 1},
		{"snd_chat", AUDIO, &CConfig::m_SndChat, 0, 1},
		{"snd_volume", AUDIO, &CConfig::m_SndVolume, 0, 100},
		{"snd_game_volume", AUDIO, &CConfig::m_SndGameVolume, 0, 100},
		{"snd_chat_volume", AUDIO, &CConfig::m_SndChatVolume, 0, 100},
		{"snd_background_music_volume", AUDIO, &CConfig::m_SndBackgroundMusicVolume, 0, 100},
		{"cl_nameplates", HUD, &CConfig::m_ClNamePlates, 0, 1},
		{"cl_nameplates_size", HUD, &CConfig::m_ClNamePlatesSize, -50, 100},
		{"cl_showchat", HUD, &CConfig::m_ClShowChat, 0, 2},
		{"cl_showfps", HUD, &CConfig::m_ClShowfps, 0, 1},
		{"cl_showhud", HUD, &CConfig::m_ClShowhud, 0, 1},
		{"cl_showhud_healthammo", HUD, &CConfig::m_ClShowhudHealthAmmo, 0, 1},
		{"cl_showhud_score", HUD, &CConfig::m_ClShowhudScore, 0, 1},
		{"cl_showhud_timer", HUD, &CConfig::m_ClShowhudTimer, 0, 1},
		{"cl_showhud_spectator_count", HUD, &CConfig::m_ClShowhudSpectatorCount, 0, 1},
		{"cl_showhud_player_position", HUD, &CConfig::m_ClShowhudPlayerPosition, 0, 1},
		{"cl_showhud_player_speed", HUD, &CConfig::m_ClShowhudPlayerSpeed, 0, 1},
		{"cl_showhud_player_angle", HUD, &CConfig::m_ClShowhudPlayerAngle, 0, 1},
		{"cl_showhud_jumps_indicator", HUD, &CConfig::m_ClShowhudJumpsIndicator, 0, 1},
		{"tc_nameplate_ping_circle", TCLIENT_OPTIONS, &CConfig::m_TcNameplatePingCircle, 0, 1},
		{"tc_nameplate_country", TCLIENT_OPTIONS, &CConfig::m_TcNameplateCountry, 0, 1},
		{"tc_nameplate_skins", TCLIENT_OPTIONS, &CConfig::m_TcNameplateSkins, 0, 1},
		{"tc_color_freeze", TCLIENT_OPTIONS, &CConfig::m_TcColorFreeze, 0, 1},
		{"tc_color_freeze_darken", TCLIENT_OPTIONS, &CConfig::m_TcColorFreezeDarken, 0, 100},
		{"tc_color_freeze_feet", TCLIENT_OPTIONS, &CConfig::m_TcColorFreezeFeet, 0, 1},
		{"tc_frozen_tees_text", TCLIENT_OPTIONS, &CConfig::m_TcShowFrozenText, 0, 2},
		{"tc_frozen_tees_hud", TCLIENT_OPTIONS, &CConfig::m_TcShowFrozenHud, 0, 1},
		{"tc_frozen_tees_hud_skins", TCLIENT_OPTIONS, &CConfig::m_TcShowFrozenHudSkins, 0, 1},
	};

	// Parse data records only. No console, expansion, command chains or scripts.
	bool Parse(const string &Line, CEntry &E)
	{
		if(Line.empty() || Line.size() > 512 || Line.find('\0') != string::npos ||
			Line.find(';') != string::npos || !str_utf8_check(Line.c_str()))
			return false;
		std::istringstream In(Line);
		E = {};
		if(!(In >> E.Key >> std::quoted(E.A)))
			return false;
		if(E.Key == "bind" || E.Key == "asset" || E.Key == "add_friend" || E.Key == "add_favorite")
		{
			In >> std::ws;
			if(!In.eof() && !(In >> std::quoted(E.B)))
				return false;
		}
		In >> std::ws;
		for(const auto *pPart : {&E.Key, &E.A, &E.B})
			for(unsigned char C : *pPart)
				if(C < 32 || C == 127)
					return false;
		return In.eof();
	}

	bool Action(const string &Value)
	{
		for(const char *p : {"+left", "+right", "+jump", "+hook", "+fire", "+weapon1", "+weapon2", "+weapon3", "+weapon4", "+weapon5", "+nextweapon", "+prevweapon", "+scoreboard", "+show_chat", "+emote", "+spectate", "+showhookcoll", "kill", "vote yes", "vote no", "chat all", "chat team", "zoom+", "zoom-", "zoom"})
			if(Value == p)
				return true;
		return false;
	}

	bool Number(const string &Value, int Min, int Max, int &Result)
	{
		const char *pEnd = Value.data() + Value.size();
		auto R = std::from_chars(Value.data(), pEnd, Result);
		return R.ec == std::errc{} && R.ptr == pEnd && Result >= Min && Result <= Max;
	}

	bool SafeName(const string &Name)
	{
		if(Name.empty() || Name.size() > 64 || Name.find_first_of("/\\:*?\"<>|;") != string::npos ||
			Name.find("..") != string::npos || Name.front() == '.' || Name.back() == ' ' || Name.back() == '.' ||
			!str_utf8_check(Name.c_str()))
			return false;
		for(unsigned char C : Name)
			if(C < 32 || C == 127)
				return false;
		string Base = Name.substr(0, Name.find('.'));
		for(auto &C : Base)
			if(C >= 'a' && C <= 'z')
				C -= 32;
		return Base != "CON" && Base != "PRN" && Base != "AUX" && Base != "NUL" &&
			!Base.starts_with("COM") && !Base.starts_with("LPT");
	}

	int Group(const CEntry &E)
	{
		if(E.Key == "bind" && Action(E.B)) return CONTROLS;
		if(E.Key == "player_name" || E.Key == "player_clan" || E.Key == "player_skin" ||
			E.Key == "player_color_body" || E.Key == "player_color_feet") return IDENTITY;
		if(E.Key == "add_friend" || E.Key == "add_favorite") return SOCIAL;
		for(const auto &S : SETTINGS)
			if(E.Key == S.Name) return S.Group;
		return -1;
	}

	// A non-null output validates the record and captures its inverse without applying it.
	bool Change(CGameClient *G, const CEntry &E, CEntry *pInverse, bool Undo)
	{
		if(pInverse)
			*pInverse = E;
		for(const auto &S : SETTINGS)
		{
			if(E.Key != S.Name) continue;
			int N;
			if(!Number(E.A, S.Min, S.Max, N)) return false;
			int &Value = g_Config.*S.Field;
			if(pInverse) pInverse->A = std::to_string(Value);
			else Value = N;
			return true;
		}
		if(E.Key == "player_color_body" || E.Key == "player_color_feet")
		{
			int N;
			if(!Number(E.A, 0, 0xffffff, N)) return false;
			unsigned &Value = E.Key == "player_color_body" ? g_Config.m_ClPlayerColorBody : g_Config.m_ClPlayerColorFeet;
			if(pInverse)
			{
				if(Value > 0xffffff) return false;
				pInverse->A = std::to_string(Value);
			}
			else Value = N;
			return true;
		}
		auto Text = [&](auto &Field) {
			if(E.A.size() >= sizeof(Field) || E.A.find_first_of("\"\\") != string::npos) return false;
			if(pInverse)
			{
				pInverse->A = Field;
				if(pInverse->A.find_first_of("\"\\;\r\n") != string::npos) return false;
			}
			else str_copy(Field, E.A.c_str());
			return true;
		};
		if(E.Key == "player_name") return Text(g_Config.m_PlayerName);
		if(E.Key == "player_clan") return Text(g_Config.m_PlayerClan);
		if(E.Key == "player_skin") return SafeName(E.A) && SafeName(g_Config.m_ClPlayerSkin) && Text(g_Config.m_ClPlayerSkin);
		if(E.Key == "bind")
		{
			if(!Action(E.B) && !(Undo && E.B.empty())) return false;
			if(E.A.empty() || E.A.size() > 48 || E.A.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_+") != string::npos) return false;
			int Modifiers = KeyModifier::NONE;
			size_t Start = 0;
			for(size_t End; (End = E.A.find('+', Start)) != string::npos; Start = End + 1)
			{
				int Id = KeyModifier::CTRL;
				for(; Id < KeyModifier::COUNT; ++Id)
					if(E.A.compare(Start, End - Start, CBinds::GetModifierName(Id)) == 0) break;
				if(Id == KeyModifier::COUNT || (Modifiers & (1 << Id))) return false;
				Modifiers |= 1 << Id;
			}
			if(Start == E.A.size()) return false;
			const int Key = G->Input()->FindKeyByName(E.A.c_str() + Start);
			if(Key <= KEY_UNKNOWN || Key >= KEY_LAST || Key == KEY_ESCAPE) return false;
			if(pInverse)
			{
				pInverse->B = G->m_Binds.Get(Key, Modifiers);
				return pInverse->B.empty() || Action(pInverse->B);
			}
			G->m_Binds.Bind(Key, E.B.c_str(), false, Modifiers);
			return true;
		}
		if(E.Key == "add_friend")
		{
			if((E.A.empty() && E.B.empty()) || E.A.size() >= MAX_NAME_LENGTH || E.B.size() >= MAX_CLAN_LENGTH ||
				E.A.find_first_of("\"\\") != string::npos || E.B.find_first_of("\"\\") != string::npos) return false;
			auto *F = G->Friends();
			if(pInverse)
			{
				if(Undo) return true;
				for(int i = 0; i < F->NumFriends(); ++i)
				{
					const auto *P = F->GetFriend(i);
					if(E.A == P->m_aName && (E.B == P->m_aClan || (!E.A.empty() && g_Config.m_ClFriendsIgnoreClan)))
						return false;
				}
			}
			else if(Undo)
			{
				for(int i = 0; i < F->NumFriends(); ++i)
				{
					const auto *P = F->GetFriend(i);
					if(E.A != P->m_aName) continue;
					if(E.B == P->m_aClan)
					{
						F->RemoveFriend(E.A.c_str(), E.B.c_str());
						break;
					}
					if(g_Config.m_ClFriendsIgnoreClan && !E.A.empty()) break;
				}
			}
			else F->AddFriend(E.A.c_str(), E.B.c_str());
			return true;
		}
		if(E.Key == "add_favorite")
		{
			NETADDR Addr{};
			const bool Sixup = E.A.starts_with("tw-0.7+udp://");
			const string Host = Sixup ? E.A.substr(sizeof("tw-0.7+udp://") - 1) : E.A;
			if(Host.empty() || Host.size() >= NETADDR_MAXSTRSIZE || (!E.B.empty() && E.B != "allow_ping") ||
				Host.find_first_not_of("0123456789abcdefABCDEF.:[]") != string::npos ||
				net_addr_from_str(&Addr, Host.c_str()) != 0 || !Addr.port) return false;
			char aCanonical[NETADDR_MAXSTRSIZE];
			net_addr_str(&Addr, aCanonical, sizeof(aCanonical), true);
			if(Host != aCanonical) return false;
			if(Sixup) Addr.type |= NETTYPE_TW7;
			if(pInverse) return Undo || G->Favorites()->IsFavorite(&Addr, 1) == TRISTATE::NONE;
			if(Undo) G->Favorites()->Remove(&Addr, 1);
			else G->Favorites()->Add(&Addr, 1);
			return true;
		}
		return false;
	}

	string Utf8(const fs::path &Path)
	{
		auto Bytes = Path.generic_u8string();
		return string(Bytes.begin(), Bytes.end());
	}

	fs::path PathOf(const string &Value)
	{
		return fs::path(std::u8string(Value.begin(), Value.end()));
	}

	// Reject reparse points (including Windows junctions) at every level.
	bool PlainPath(const fs::path &Path)
	{
		if(!Path.is_absolute() || !Path.has_relative_path()) return false;
#if defined(CONF_FAMILY_WINDOWS)
		const auto Root = Path.root_name().native();
		if(Root.size() != 2 || Root[1] != L':' || GetDriveTypeW(Path.root_path().c_str()) == DRIVE_REMOTE) return false;
#endif
		for(auto P = Path; P != P.root_path(); P = P.parent_path())
		{
			if(P.filename() == ".." || P.filename() == ".") return false;
#if defined(CONF_FAMILY_WINDOWS)
			const auto Flags = GetFileAttributesW(P.c_str());
			if(Flags == INVALID_FILE_ATTRIBUTES || (Flags & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
#else
			if(!fs::exists(P) || fs::is_symlink(P)) return false;
#endif
		}
		return true;
	}

	string Read(const fs::path &P, size_t Limit)
	{
		std::error_code Ec;
		if(!PlainPath(P) || !fs::is_regular_file(P, Ec)) return {};
		const auto Size = fs::file_size(P, Ec);
		if(Ec || !Size || Size > Limit) return {};
		string Data(Size, '\0');
		std::ifstream File(P, std::ios::binary);
		if(!File.read(Data.data(), Size)) return {};
		return Data;
	}

	string Hash(const string &Data)
	{
		char aHash[SHA256_MAXSTRSIZE];
		sha256_str(sha256(Data.data(), Data.size()), aHash, sizeof(aHash));
		return aHash;
	}

	void Append(std::ostream &Out, const CEntry &E)
	{
		Out << E.Key << ' ' << std::quoted(E.A);
		if(E.Key == "bind" || E.Key == "add_friend" || E.Key == "asset")
			Out << ' ' << std::quoted(E.B);
		Out << '\n';
	}

	bool SaveBackup(IStorage *S, const string &Body)
	{
		char aPath[IO_MAX_PATH_LENGTH];
		S->GetCompletePath(IStorage::TYPE_SAVE, "ero_migration_v1.bak.tmp", aPath, sizeof(aPath));
		std::error_code Ec;
		if(fs::symlink_status(PathOf(aPath), Ec).type() != fs::file_type::not_found) return false;
		const string File = "ERO-MIGRATION-1 " + Hash(Body) + "\n" + Body;
		return EroStorage::Write(S, BACKUP, File.data(), File.size());
	}

	bool AssetPath(const string &Relative)
	{
		if(!Relative.ends_with(".png")) return false;
		for(const auto &Cat : EroMarketAssets::CATEGORIES)
		{
			const string Prefix = string(Cat.m_pDir) + "/";
			if(Relative.starts_with(Prefix) && SafeName(Relative.substr(Prefix.size(), Relative.size() - Prefix.size() - 4)))
				return true;
		}
		return false;
	}

	struct CJob final : IJob
	{
		enum EMode { FIND, SCAN, COPY, READ_BACKUP, CLEAN } Mode = FIND;
		IStorage *S = nullptr;
		fs::path Dest, Source;
		std::vector<string> Folders;
		std::vector<CEntry> Rows;
		std::vector<std::pair<string, string>> Images;
		string Body;
		unsigned Mask = 0;
		int Skipped = 0, Copied = 0;
		bool Ok = false;

		bool Separate(const fs::path &P) const
		{
			if(!PlainPath(P) || !fs::is_directory(P)) return false;
			auto Within = [](fs::path Child, const fs::path &Parent) {
				for(;; Child = Child.parent_path())
				{
					if(fs::equivalent(Child, Parent)) return true;
					if(Child == Child.root_path()) return false;
				}
			};
			return !Within(P, Dest) && !Within(Dest, P);
		}

		void ScanImages()
		{
			using namespace EroMarketAssets;
			size_t Budget = 64 * 1024 * 1024;
			int Visits = 0;
			for(int Kind = 0; Kind < NUM_KINDS; ++Kind)
			{
				const fs::path Dir = Source / CATEGORIES[Kind].m_pDir;
				if(!PlainPath(Dir) || !fs::is_directory(Dir)) continue;
				for(const auto &Item : fs::directory_iterator(Dir))
				{
					if(++Visits > 4096 || Images.size() >= 256 || !Budget) { ++Skipped; return; }
					if(Item.path().extension() != ".png") continue;
					const string Rel = string(CATEGORIES[Kind].m_pDir) + "/" + Utf8(Item.path().filename());
					if(!AssetPath(Rel) || fs::exists(Dest / PathOf(Rel))) { ++Skipped; continue; }
					const string Bytes = Read(Item.path(), std::min<size_t>(MAX_FILE, Budget));
					if(Bytes.empty()) { ++Skipped; continue; }
					Budget -= Bytes.size();
					CAsset A;
					A.m_Local = true;
					A.m_Kind = Kind;
					A.m_Size = (int)Bytes.size();
					CImageInfo Image;
					CByteBufferWriter Encoded;
					const bool Valid = PngHeader(reinterpret_cast<const uint8_t *>(Bytes.data()), Bytes.size(), Kind, A.m_Width, A.m_Height) &&
						Decode(Bytes, Image, &A) && CImageLoader::SavePng(Encoded, Image);
					Image.Free();
					if(!Valid || !Encoded.Size() || Encoded.Size() > MAX_FILE || Encoded.Size() > Budget) { ++Skipped; continue; }
					Budget -= Encoded.Size();
					Images.emplace_back(Rel, string(reinterpret_cast<const char *>(Encoded.Data()), Encoded.Size()));
				}
			}
		}

		bool Install(const string &Relative, const string &Data)
		{
			const auto Target = Dest / PathOf(Relative);
			for(const auto &Part : {Target.parent_path().parent_path(), Target.parent_path()})
			{
				if(Part == Dest.parent_path()) continue;
				if(!fs::exists(Part)) fs::create_directory(Part);
				if(!PlainPath(Part)) return false;
			}
			// Exclusive creation. Never replace a file created since the scan.
#if defined(CONF_FAMILY_WINDOWS)
			auto Tmp = Target;
			Tmp += L".ero-part";
			HANDLE Handle = CreateFileW(Tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if(Handle == INVALID_HANDLE_VALUE) return false;
			DWORD Written = 0;
			const bool Complete = WriteFile(Handle, Data.data(), (DWORD)Data.size(), &Written, nullptr) && Written == Data.size() && FlushFileBuffers(Handle);
			CloseHandle(Handle);
			if(Complete && MoveFileW(Tmp.c_str(), Target.c_str())) return true;
			DeleteFileW(Tmp.c_str());
			return false;
#else
			FILE *F = fopen(Target.c_str(), "wbx");
			if(!F) return false;
			bool Written = fwrite(Data.data(), 1, Data.size(), F) == Data.size();
			if(fclose(F) != 0 || !Written)
			{
				fs::remove(Target);
				return false;
			}
			return true;
#endif
		}

		void Run() override
		{
			try
			{
				Dest = fs::absolute(Dest).lexically_normal();
				if(!PlainPath(Dest)) return;
				if(Mode == FIND)
				{
					for(const char *pName : {"DDNet", "TClient", "BestClient", "Teeworlds"})
					{
						char aPath[IO_MAX_PATH_LENGTH];
						if(fs_storage_path(pName, aPath, sizeof(aPath))) continue;
						const auto P = PathOf(aPath);
						if(!Separate(P)) continue;
						for(const auto *pConfig : CONFIGS)
							if(fs::is_regular_file(P / pConfig) && PlainPath(P / pConfig))
							{
								Folders.push_back(Utf8(P));
								break;
							}
					}
				}
				else if(Mode == SCAN)
				{
					if(!Separate(Source)) return;
					for(const char *pConfig : CONFIGS)
					{
						std::istringstream In(Read(Source / pConfig, 2 * 1024 * 1024));
						string Line;
						while(std::getline(In, Line))
						{
							if(Rows.size() >= 4096) { ++Skipped; break; }
							CEntry E;
							if(!Parse(Line, E)) continue;
							const int Id = Group(E);
							if(Id >= 0 && (Mask & (1u << Id))) Rows.push_back(E);
						}
					}
					if(Mask & (1u << ASSETS)) ScanImages();
				}
				else if(Mode == COPY)
				{
					std::ostringstream Added;
					for(const auto &[Rel, Data] : Images)
					{
						bool Installed = false;
						try
						{
							Installed = Install(Rel, Data);
						}
						catch(const fs::filesystem_error &)
						{
							// An inaccessible or conflicting resource must not invalidate earlier imports.
						}
						if(Installed)
						{
							Append(Added, {"asset", Rel, Hash(Data)});
							++Copied;
						}
						else ++Skipped;
					}
					if(Copied && !SaveBackup(S, Body + Added.str()))
					{
						// Do not leave untracked additions if committing the manifest fails.
						std::istringstream In(Added.str());
						string Line;
						while(std::getline(In, Line))
						{
							CEntry E;
							if(!Parse(Line, E) || !AssetPath(E.A)) continue;
							const auto File = Dest / PathOf(E.A);
							if(Hash(Read(File, EroMarketAssets::MAX_FILE)) == E.B)
								fs::remove(File);
						}
						return;
					}
				}
				else if(Mode == READ_BACKUP)
				{
					const string Data = Read(Dest / BACKUP, 2 * 1024 * 1024);
					const auto End = Data.find('\n');
					if(End == string::npos) return;
					Body = Data.substr(End + 1);
					if(Data.substr(0, End) != "ERO-MIGRATION-1 " + Hash(Body)) return;
					std::istringstream In(Body);
					string Line;
					while(std::getline(In, Line))
					{
						CEntry E;
						if(!Parse(Line, E) || Rows.size() >= 4352) return;
						if(E.Key == "asset")
						{
							if(!AssetPath(E.A)) return;
							Images.emplace_back(E.A, E.B);
						}
						else Rows.push_back(E);
					}
				}
				else
				{
					for(const auto &[Rel, Expected] : Images)
					{
						const auto File = Dest / PathOf(Rel);
						const auto Bytes = Read(File, EroMarketAssets::MAX_FILE);
						if(!Bytes.empty() && Hash(Bytes) == Expected) fs::remove(File);
						else ++Skipped;
					}
					fs::remove(Dest / BACKUP);
				}
				Ok = true;
			}
			catch(const std::exception &)
			{
				// Filesystem errors are reported without exposing private source paths.
			}
		}
	};

	bool Apply(CGameClient *G, CJob &Job, bool Undo)
	{
		if(!g_Config.m_ClSaveSettings || G->Client()->State() != IClient::STATE_OFFLINE) return false;
		std::vector<CEntry> Before, Changes;
		std::ostringstream Out;
		int Slots = IFriends::MAX_FRIENDS - G->Friends()->NumFriends();
		for(const auto &E : Job.Rows)
		{
			CEntry Old;
			if(!Change(G, E, &Old, Undo) || (!Undo && E.Key == "add_friend" && Slots-- <= 0))
			{
				if(Undo) return false;
				++Job.Skipped;
				continue;
			}
			Before.push_back(Old);
			Changes.push_back(E);
			Append(Out, Old);
		}
		if(Changes.empty() && Job.Images.empty()) return false;
		if(!Undo)
		{
			Job.Body = Out.str();
			if(!SaveBackup(G->Storage(), Job.Body)) return false;
		}
		for(const auto &E : Changes)
			Change(G, E, nullptr, Undo);
		if(!G->ConfigManager()->Save())
		{
			for(const auto &Old : Before)
				Change(G, Old, nullptr, !Undo);
			G->ConfigManager()->Save();
			return false;
		}
		return true;
	}
}

bool Draw(CGameClient *G, CUIRect Area, bool First)
{
	static std::shared_ptr<CJob> Work, Preview;
	static CLineInputBuffered<IO_MAX_PATH_LENGTH> Folder;
	static std::vector<string> Sources;
	static unsigned Mask = (1u << GROUPS) - 1;
	static bool Started = false;
	static int Keys[32];
	static string Status;
	static bool Imported = false;
	static char aResult[192];
	const auto T = EroBrowserStyle::Palette();
	auto *U = G->Ui();
	auto Row = [&](float Height = 22.f) {
		CUIRect L;
		Area.HSplitTop(Height, &L, &Area);
		Area.HSplitTop(4, nullptr, &Area);
		return L;
	};
	auto Cell = [](CUIRect L, int I, int N) {
		const float W = (L.w + 4) / N;
		return CUIRect{L.x + W * I, L.y, W - 4, L.h};
	};
	auto Button = [&](int Id, CUIRect L, const char *pText, bool On = false) {
		L.Draw(On ? T.m_Accent.WithAlpha(.32f) : T.m_Text.WithAlpha(U->MouseHovered(&L) ? .14f : .065f), IGraphics::CORNER_ALL, 4);
		U->DoLabel(&L, pText, 11, TEXTALIGN_MC);
		return U->DoButtonLogic(&Keys[Id], 0, &L, BUTTONFLAG_LEFT);
	};
	auto Label = [&](const char *pText) {
		CUIRect L = Row(17);
		U->DoLabel(&L, pText, 11, TEXTALIGN_ML);
	};
	auto Start = [&](CJob::EMode Mode) {
		Work = std::make_shared<CJob>();
		Work->Mode = Mode;
		Work->Mask = Mask;
		Work->S = G->Storage();
		char aPath[IO_MAX_PATH_LENGTH];
		G->Storage()->GetCompletePath(IStorage::TYPE_SAVE, "", aPath, sizeof(aPath));
		Work->Dest = PathOf(aPath[0] ? aPath : ".");
		if(Mode == CJob::SCAN) Work->Source = PathOf(Folder.GetString());
		if(Preview)
		{
			Work->Body = std::move(Preview->Body);
			Work->Images = std::move(Preview->Images);
			Work->Skipped = Preview->Skipped;
			Preview.reset();
		}
		G->Engine()->AddJob(Work);
	};
	if(First)
	{
		const float Width = std::min(490.f, Area.w - 16);
		Area = {Area.x + (Area.w - Width) / 2, Area.y + (Area.h - 362) / 2, Width, 362};
		Area.Draw(T.m_Panel, IGraphics::CORNER_ALL, 8);
		Area.Margin(14, &Area);
		CUIRect Title = Row(26);
		U->DoLabel(&Title, "Ero Migration", 17, TEXTALIGN_ML);
	}
	if(G->Client()->State() != IClient::STATE_OFFLINE)
	{
		Label(Localize("Import is available from the main menu."));
		return false;
	}
	if(!Started)
	{
		Started = true;
		Start(CJob::FIND);
	}
	if(Work && Work->Done())
	{
		auto Result = std::move(Work);
		Status = Localize("Migration failed. Check the folder or backup.");
		if(Result->Ok)
		{
			if(Result->Mode == CJob::FIND)
			{
				Sources = std::move(Result->Folders);
				if(!Sources.empty()) Folder.Set(Sources.front().c_str());
				Status = Sources.empty() ? Localize("No config found. Paste a local folder path.") : Localize("Select a source or paste another folder path.");
			}
			else if(Result->Mode == CJob::SCAN || Result->Mode == CJob::READ_BACKUP)
			{
				if(Result->Rows.empty() && Result->Images.empty())
					Status = Localize("No compatible entries found.");
				else
				{
					Preview = Result;
					str_format(aResult, sizeof(aResult), Localize("Candidates: %d   PNG: %d   Skipped: %d"), (int)Result->Rows.size(), (int)Result->Images.size(), Result->Skipped);
					Status = aResult;
				}
			}
			else
			{
				str_format(aResult, sizeof(aResult), Localize("Done. PNG added: %d   Skipped: %d. Restart the client."), Result->Copied, Result->Skipped);
				Status = aResult;
			}
		}
	}
	if(Work)
	{
		Label(Localize("Preparing migration…"));
		return false;
	}
	Label(Status.c_str());
	if(Preview)
	{
		const bool Undo = Preview->Mode == CJob::READ_BACKUP;
		Label(Undo ? Localize("Restore changed settings and remove unchanged imported PNGs?") :
			Localize("This replaces the previous migration backup. Existing PNGs are kept."));
		CUIRect L = Row();
		if(Button(20, Cell(L, 0, 2), Undo ? Localize("Restore") : Localize("Import"), true))
		{
			if(Apply(G, *Preview, Undo))
			{
				Imported = !Undo;
				Start(Undo ? CJob::CLEAN : CJob::COPY);
			}
			else
			{
				Status = Localize("Cannot apply. Check saving and compatible settings.");
				Preview.reset();
			}
		}
		if(Button(21, Cell(L, 1, 2), Localize("Cancel")))
		{
			Preview.reset();
			Status = "";
		}
		return false;
	}
	if(!Sources.empty())
	{
		auto L = Row();
		for(size_t i = 0; i < Sources.size(); ++i)
			if(Button(10 + i, Cell(L, i, Sources.size()), fs_filename(Sources[i].c_str()), Sources[i] == Folder.GetString()))
				Folder.Set(Sources[i].c_str());
	}
	Folder.SetEmptyText(Localize("Absolute path to the client configuration folder"));
	CUIRect PathRow = Row();
#if defined(CONF_FAMILY_WINDOWS)
	CUIRect Browse;
	PathRow.VSplitRight(32, &PathRow, &Browse);
	if(Button(22, Browse, "..."))
	{
		BROWSEINFOW Info{};
		Info.hwndOwner = GetActiveWindow();
		Info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_EDITBOX;
		const auto Title = windows_utf8_to_wide(Localize("Choose a configuration folder"));
		Info.lpszTitle = Title.c_str();
		if(auto *pId = SHBrowseForFolderW(&Info))
		{
			wchar_t aPath[MAX_PATH];
			if(SHGetPathFromIDListW(pId, aPath))
			{
				auto Value = windows_wide_to_utf8(aPath);
				if(Value) Folder.Set(Value->c_str());
			}
			CoTaskMemFree(pId);
		}
	}
#endif
	EroBrowserStyle::Field(U, &Folder, PathRow, 11, T.m_Text.WithAlpha(.08f));
	const char *apNames[] = {Localize("Controls and binds"), Localize("Name, clan and skin"), Localize("Graphics"), Localize("Sound"),
		Localize("HUD"), Localize("Friends and favorites"), Localize("PNG resources"), "TClient"};
	for(int i = 0; i < GROUPS; i += 2)
	{
		auto L = Row();
		for(int j : {i, i + 1})
			if(Button(j, Cell(L, j - i, 2), apNames[j], Mask & (1u << j))) Mask ^= 1u << j;
	}
	Label(Localize("Only supported values and single-action binds are imported."));
	auto L = Row();
	if(Button(16, Cell(L, 0, 2), Localize("Preview import"), true))
	{
		if(Mask && Folder.GetString()[0]) Start(CJob::SCAN);
		else Status = Localize("Choose a folder and at least one category.");
	}
	if(First)
		return Button(17, Cell(L, 1, 2), Imported ? Localize("Continue") : Localize("Continue without import")) || U->ConsumeHotkey(CUi::HOTKEY_ESCAPE);
	if(!Work && Button(18, Cell(L, 1, 2), Localize("Undo migration"))) Start(CJob::READ_BACKUP);
	return false;
}
}
