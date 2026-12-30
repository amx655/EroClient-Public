#include "ero_market.h"
#include "ero_friends.h"

#include "ero_browser_style.h"
#include "ero_experience.h"
#include "ero_market_assets.h"
#include "ero_mix_search.h"
#include "ero_pack.h"
#include "ero_sakura.h"
#include "ero_session.h"
#include "ero_settings_memory.h"
#include "ero_themes.h"

#include <base/hash.h>
#include <base/log.h>
#include <base/time.h>

#include <engine/engine.h>
#include <engine/font_icons.h>
#include <engine/http.h>
#include <engine/image.h>
#include <engine/gfx/image_manipulation.h>
#include <engine/gfx/sprite_quality.h>
#include <sstream>
#include <engine/keys.h>
#include <engine/shared/config.h>
#include <engine/shared/jobs.h>
#include <engine/shared/json.h>
#include <engine/shared/jsonwriter.h>
#include <engine/storage.h>

#include <generated/client_data.h>

#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

void EroPresetPanel(CGameClient *, CUIRect);
using namespace EroMarketAssets;
using namespace Sakura;
namespace
{
	struct CMarket
	{
		bool m_Init = false, m_Popular = false, m_Rendered = false, m_WasVisible = false;
		int m_Kind = GAME, m_Page = 1, m_Total = 0, m_View = 0, m_LocalPage = 0;
		CLineInputBuffered<50> m_Search;
		std::string m_Status, m_CachedPage, m_PageCache, m_Selected, m_Cursor, m_Query, m_Backdrop;
		IGraphics::CTextureHandle m_BackdropTexture;
		int m_BackdropWidth = 1, m_BackdropHeight = 1;
		std::vector<CAsset> m_Items, m_Previous;
		bool m_KeepScroll = false;
		int m_Weapon = 0;
		std::map<std::string, CAsset> m_Library;
		std::shared_ptr<IHttpRequest> m_Catalog, m_Download;
		CAsset m_Downloading;
		std::map<std::string, IGraphics::CTextureHandle> m_Textures;
		struct CPreview
		{
			CAsset m_Asset;
			enum { DISK, THUMB, ORIGINAL } m_Source = DISK;
			bool m_Detail = false;
			std::shared_ptr<IHttpRequest> m_Request;
			std::shared_ptr<CAssetValidation> m_Job;

			void Cancel()
			{
				if(m_Request)
					m_Request->Abort();
				if(m_Job)
					m_Job->Abort();
			}
		};
		std::map<std::string, CPreview> m_Pending;
		std::map<std::string, double> m_Arrived;
		std::string m_FailedInstall;
		struct CLocation
		{
			int m_Page = 1;
			std::string m_Query;
			std::vector<CAsset> m_Previous;
		};
		CLocation m_Locations[NUM_KINDS + 7];
		std::vector<std::string> m_History;
		std::set<std::string> m_Failed, m_Favorites, m_Installed;
		bool m_StageDownload = false, m_PresetFailed = false;
		std::shared_ptr<CAssetValidation> m_Validation;
		std::string m_DetailBytes, m_DetailHash;
		bool Busy() const { return m_Download || m_Validation; }
		std::chrono::nanoseconds m_LastQuery{};
		IHttp *m_Http = nullptr;

		std::shared_ptr<CLibraryScan> m_Scan;
		std::shared_ptr<CCacheScan> m_CacheScan;
		std::deque<CCacheScan::CEntry> m_Cache;
		int64_t m_CacheBytes = 0;
		int m_Limit = 64;
		bool m_CacheReady = false, m_Clear = false, m_Overflow = false, m_CacheError = false;
		bool m_Indexed = false, m_Dirty = true, m_RestoreLocal = false;
		unsigned m_Revision = 0;
		CLineInputBuffered<64> m_Filter;
		int m_Category = -1, m_Source = 0, m_Order = 0;
		std::vector<CAsset> m_Filtered;
		std::string m_LastFilter;
		std::vector<std::string> m_RetryKeys, m_Results;

		void Scan(CGameClient *G, bool Refresh = false)
		{
			if(!m_Scan && (!m_Indexed || Refresh))
			{
				m_Scan = std::make_shared<CLibraryScan>(G->Storage());
				G->Engine()->AddJob(m_Scan);
			}
		}

		void ScanCache(CGameClient *G)
		{
			m_CacheReady = false;
			m_CacheScan = std::make_shared<CCacheScan>(G->Storage());
			G->Engine()->AddJob(m_CacheScan);
		}

		void Cache(CGameClient *G, const std::string &Path, const std::string &Bytes)
		{
			if(!m_CacheReady || m_Clear || m_Overflow || m_CacheError || !m_Limit || Bytes.empty())
				return;
			auto It = std::find_if(m_Cache.begin(), m_Cache.end(), [&](const auto &E) { return E.m_Path == Path; });
			if(m_CacheBytes > int64_t(m_Limit) * 1048576)
				return;
			if(m_Cache.size() >= 4096 && It == m_Cache.end())
				return;
			if(!Store(G->Storage(), Path, Bytes))
			{
				m_Status = "Cannot save file";
				return;
			}
			if(It != m_Cache.end())
			{
				m_CacheBytes -= It->m_Size;
				m_Cache.erase(It);
			}
			m_Cache.push_back({Path, int64_t(Bytes.size()), 0});
			m_CacheBytes += Bytes.size();
		}

		void Manage(CGameClient *G)
		{
			if(m_Scan && m_Scan->State() == IJob::STATE_DONE)
			{
				std::set<std::string> Paths;
				for(auto It = m_Library.begin(); It != m_Library.end();)
				{
					if(It->second.m_Local)
					{
						m_Installed.erase(It->first);
						m_Favorites.erase(It->first);
						It = m_Library.erase(It);
						continue;
					}
					Paths.insert(It->second.Path());
					++It;
				}
				for(auto &A : m_Scan->m_Assets)
				{
					if(Paths.count(A.Path()))
						continue;
					const auto Key = A.Key();
					m_Installed.insert(Key);
					if(m_Scan->m_Stars.count(Key))
						m_Favorites.insert(Key);
					m_Library.emplace(Key, std::move(A));
				}
				m_Scan.reset();
				m_Dirty = m_Indexed = true;
				++m_Revision;
				if(m_RestoreLocal)
				{
					m_RestoreLocal = false;
					for(const auto *pKey : {&m_Cursor, &m_Backdrop})
					{
						auto It = m_Library.find(*pKey);
						if(It != m_Library.end() && It->second.m_Local && It->second.m_Kind == (pKey == &m_Cursor ? CURSOR : MAPART))
							Apply(G, It->second, true);
					}
				}
			}
			if(m_CacheScan && m_CacheScan->State() == IJob::STATE_DONE)
			{
				m_Overflow = m_CacheScan->m_Overflow;
				m_CacheBytes = 0;
				m_Cache.clear();
				for(auto &E : m_CacheScan->m_Files)
				{
					m_CacheBytes += E.m_Size;
					m_Cache.push_back(std::move(E));
				}
				m_CacheScan.reset();
				m_CacheReady = true;
			}
			// Limit disk work per frame. Only names owned by this cache enter the deque.
			for(int I = 0; m_CacheReady && !m_CacheError && !m_Cache.empty() && I < 4 &&
				(m_Clear || m_Overflow || m_CacheBytes > int64_t(m_Limit) * 1048576); ++I)
			{
				const auto &E = m_Cache.front();
				if(!G->Storage()->RemoveFile(E.m_Path.c_str(), IStorage::TYPE_SAVE) && G->Storage()->FileExists(E.m_Path.c_str(), IStorage::TYPE_SAVE))
				{
					m_CacheError = true;
					m_Clear = false;
					m_Status = "Cache cleanup failed";
					break;
				}
				m_CacheBytes -= E.m_Size;
				m_Cache.pop_front();
			}
			if(m_CacheReady && m_Cache.empty())
			{
				if(m_Overflow)
					ScanCache(G);
				else
					m_Clear = false;
			}
		}

		void Filter()
		{
			if(!m_Dirty && m_LastFilter == m_Filter.GetString())
				return;
			m_Dirty = false;
			m_LastFilter = m_Filter.GetString();
			m_Filtered.clear();
			for(const auto &[Key, A] : m_Library)
			{
				if(!(m_View == 1 ? m_Installed.count(Key) : m_Favorites.count(Key)))
					continue;
				if(m_Category >= 0 && A.m_Kind != m_Category)
					continue;
				if((m_Source == 1 && !A.m_Local) || (m_Source == 2 && A.m_Local) || (m_Source == 3 && !m_Favorites.count(Key)))
					continue;
				if(Matches(A, m_LastFilter.c_str()))
					m_Filtered.push_back(A);
			}
			std::stable_sort(m_Filtered.begin(), m_Filtered.end(), [&](const CAsset &A, const CAsset &B) {
				if(m_Order == 2 && A.m_Size != B.m_Size)
					return A.m_Size < B.m_Size;
				if(m_Order == 3 && A.m_Author != B.m_Author)
					return A.m_Author < B.m_Author;
				const int Compare = str_utf8_comp_nocase(A.m_Name.c_str(), B.m_Name.c_str());
				return m_Order == 1 ? Compare > 0 : Compare < 0;
			});
		}

		void DropPreviews(CGameClient *G)
		{
			for(auto &[Key, Preview] : m_Pending)
				Preview.Cancel();
			m_Pending.clear();
			m_Arrived.clear();
			std::string{}.swap(m_DetailBytes);
			m_DetailHash.clear();
			for(auto &It : m_Textures)
				G->Graphics()->UnloadTexture(&It.second);
			m_Textures.clear();
			m_Failed.clear();
		}
		void Remember(CGameClient *G, const CAsset &A)
		{
			m_Dirty = true;
			if(A.m_Local)
				return;
			m_Library[A.Key()] = A;
			++m_Revision;
			Store(G->Storage(), "ero-market/library/" + A.Key() + ".json", Serialize(A));
		}
		void Init(CGameClient *G)
		{
			if(m_Init)
				return;
			m_Init = true;
			auto *S = G->Storage();
			for(auto D : {"ero-market", "ero-market/library", "ero-market/favorites", "ero-market/cache", "ero-market/cursors", "assets", "assets/game", "assets/entities", "assets/particles", "assets/emoticons", "skins", "mapres"})
				S->CreateFolder(D, IStorage::TYPE_SAVE);
			std::vector<std::string> Files;
			S->ListDirectory(IStorage::TYPE_SAVE, "ero-market/library", [](const char *N, int Dir, int, void *U) {auto &V=*static_cast<std::vector<std::string> *>(U);if(!Dir && str_endswith(N,".json") && V.size()<4096) V.emplace_back(N);return 0; }, &Files);
			for(const auto &Name : Files)
			{
				auto B = Read(S, "ero-market/library/" + Name, 4096);
				Json J(JsonParse(B.data(), B.size()), json_value_free);
				CAsset A;
				if(J && ParseAsset(*J, Number(*J, "kind"), A) && Name == A.Key() + ".json")
				{
					m_Library[A.Key()] = A;
					if(S->FileExists(A.Path().c_str(), IStorage::TYPE_SAVE))
						m_Installed.insert(A.Key());
					if(S->FileExists(("ero-market/favorites/" + A.Key()).c_str(), IStorage::TYPE_SAVE))
						m_Favorites.insert(A.Key());
				}
			}
			const auto Limit = Read(S, "ero-market/cache-limit", 3);
			m_Limit = Limit == "16" ? 16 : Limit == "256" ? 256 : Limit == "0" ? 0 : 64;
			auto History = Read(S, "ero-market/history.json", 32768);
			Json Entries(JsonParse(History.data(), History.size()), json_value_free);
			if(Entries && Entries->type == json_array)
			{
				for(unsigned I = 0; I < std::min(32u, Entries->u.array.length); ++I)
				{
					const auto &Entry = (*Entries)[int(I)];
					if(Entry.type == json_string && Entry.u.string.length < 256)
					{
						m_History.emplace_back((const char *)Entry);
						m_RetryKeys.emplace_back();
						m_Results.emplace_back();
					}
					else if(Entry.type == json_object)
					{
						const auto Key = Field(Entry, "key");
						const auto Status = Field(Entry, "status");
						if(m_Library.count(Key) && Status.size() < 128)
						{
							m_History.push_back(m_Library.at(Key).m_Name + "  ·  " + Localize(Status.c_str()));
							m_RetryKeys.push_back(Key);
							m_Results.push_back(Status);
						}
					}
				}
			}
			m_Cursor = Read(S, "ero-market/cursor", 64);
			m_Backdrop = Read(S, "ero-market/backdrop", 64);
			m_RestoreLocal = m_Cursor.starts_with("local_") || m_Backdrop.starts_with("local_");
			if(m_RestoreLocal)
				Scan(G);
			for(const auto &It : m_Library)
				if((It.second.m_Kind == CURSOR && It.first == m_Cursor) || (It.second.m_Kind == MAPART && It.first == m_Backdrop))
					Apply(G, It.second, true);
		}
		bool ParsePage(const std::string &B)
		{
			Json J(JsonParse(B.data(), B.size()), json_value_free);
			if(!J)
				return false;
			const auto &R = (*J)["result"], &Items = R["items"];
			int Total = Number(R, "totalCount");
			if(Total < 0 || Total > 10000000 || Items.type != json_array || Items.u.array.length > PAGE_SIZE)
				return false;
			std::vector<CAsset> List;
			for(unsigned i = 0; i < Items.u.array.length; ++i)
			{
				CAsset A;
				if(ParseAsset(Items[int(i)], m_Kind, A))
					List.push_back(A);
			}
			m_Items = std::move(List);
			m_Total = Total;
			return true;
		}
		void Page(CGameClient *G, bool Network, bool Append = false)
		{
			if(m_Catalog)
				m_Catalog->Abort();
			m_Catalog.reset();
			if(Append && m_Previous.size() < PAGE_SIZE * 9)
			{
				m_Previous.insert(m_Previous.end(), m_Items.begin(), m_Items.end());
				m_KeepScroll = true;
			}
			else
			{
				m_Previous.clear();
				m_KeepScroll = false;
			}
			if(!Append)
				DropPreviews(G);
			m_Selected.clear();
			m_Items.clear();
			m_Total = 0;
			m_Query.clear();
			if(!Network)
				return;
			const auto Url = CTeeDataProvider::Page(m_Kind, m_Page, m_Search.GetString(), m_Popular);
			m_PageCache = "ero-market/cache/" + Digest(Url.data(), Url.size()) + ".json";
			m_CachedPage = Read(G->Storage(), m_PageCache, 1024 * 1024);
			bool Cached = ParsePage(m_CachedPage);
			if(!Cached)
				m_CachedPage.clear();
			m_Status = Cached ? "Cached catalog" : "";
			m_Query = Network ? Url : "";
		}
		bool Apply(CGameClient *G, const CAsset &A, bool Restoring = false)
		{
			auto Bytes = ReadAsset(G->Storage(), A);
			CImageInfo Img;
			if(!Decode(Bytes, Img, &A))
			{
				m_Status = "Invalid or incompatible PNG";
				return false;
			}
			return ApplyValidated(G, A, Img, Restoring);
		}
		bool ApplyValidated(CGameClient *G, const CAsset &A, CImageInfo &Img, bool Restoring = false)
		{
			auto N = A.LocalName();
			const char *Name = N.c_str();
			switch(A.m_Kind)
			{
			case GAME:
				G->LoadGameSkin(Name);
				str_copy(g_Config.m_ClAssetGame, Name);
				break;
			case PARTICLES:
				G->LoadParticlesSkin(Name);
				str_copy(g_Config.m_ClAssetParticles, Name);
				break;
			case EMOTES:
				G->LoadEmoticonsSkin(Name);
				str_copy(g_Config.m_ClAssetEmoticons, Name);
				break;
			case ENTITIES:
				G->m_MapImages.ChangeEntitiesPath(Name);
				str_copy(g_Config.m_ClAssetsEntities, Name);
				break;
			case SKIN:
				if(g_Config.m_ClVanillaSkinsOnly)
				{
					m_Status = "Disable vanilla-only skins to apply";
					return false;
				}
				G->m_Skins.RegisterLocalSkin(Name);
				str_copy(g_Config.m_ClPlayerSkin, Name);
				if(G->Client()->State() == IClient::STATE_ONLINE)
				{
					if(G->Client()->IsSixup())
					{
						m_Status = "Saved for a Teeworlds 0.6 server";
						return true;
					}
					G->SendInfo(false);
				}
				break;
			case MAPART:
			{
				auto Tex = G->Graphics()->LoadTextureRawMove(Img, 0, Name);
				if(!Tex.IsValid() || Tex.IsNullTexture())
				{
					m_Status = "Texture upload failed";
					return false;
				}
				if(m_BackdropTexture.IsValid())
					G->Graphics()->UnloadTexture(&m_BackdropTexture);
				m_BackdropTexture = Tex;
				m_Backdrop = A.Key();
				if(!Restoring)
					g_Config.m_EroHomeScene = 5;
				m_BackdropWidth = A.m_Width;
				m_BackdropHeight = A.m_Height;
				Store(G->Storage(), "ero-market/backdrop", m_Backdrop);
				break;
			}
			case CURSOR:
			{
				auto Tex = G->Graphics()->LoadTextureRawMove(Img, 0, Name);
				if(!Tex.IsValid() || Tex.IsNullTexture())
				{
					m_Status = "Texture upload failed";
					return false;
				}
				auto &Old = g_pData->m_aImages[IMAGE_CURSOR].m_Id;
				G->Graphics()->UnloadTexture(&Old);
				Old = Tex;
				m_Cursor = A.Key();
				Store(G->Storage(), "ero-market/cursor", m_Cursor);
				break;
			}
			}
			m_Status = "Applied";
			return true;
		}
		bool Active(const CAsset &A) const
		{
			const char *Names[] = {g_Config.m_ClAssetGame, g_Config.m_ClPlayerSkin, g_Config.m_ClAssetsEntities, g_Config.m_ClAssetParticles, g_Config.m_ClAssetEmoticons};
			if(A.m_Kind == MAPART)
				return m_Backdrop == A.Key() && m_BackdropTexture.IsValid();
			return A.m_Kind == CURSOR ? m_Cursor == A.Key() : A.LocalName() == Names[A.m_Kind];
		}
		void Install(CGameClient *G, const CAsset &A, bool Stage = false)
		{
			if(Busy())
				return;
			if(!Stage && G->Storage()->FileExists(A.Path().c_str(), IStorage::TYPE_SAVE))
			{
				auto Bytes = ReadAsset(G->Storage(), A);
				CImageInfo Image;
				if(Decode(Bytes, Image, &A))
				{
					ApplyValidated(G, A, Image);
					return;
				}
			}
			if(A.m_Local || G->Storage()->FileExists(A.Path().c_str(), IStorage::TYPE_SAVE))
			{
				m_Status = "Existing file kept";
				m_PresetFailed = Stage;
				return;
			}
			m_StageDownload = Stage;
			m_Downloading = A;
			m_FailedInstall.clear();
			if(m_DetailHash == A.m_Hash && !m_DetailBytes.empty())
			{
				StartValidation(G, m_DetailBytes);
				return;
			}
			auto Cached = Read(G->Storage(), "ero-market/cache/orig-" + A.m_Hash + ".png", MAX_FILE);
			if(!Cached.empty() && Digest(Cached.data(), Cached.size()) == A.m_Hash)
			{
				StartValidation(G, std::move(Cached));
				return;
			}
			m_Download = CTeeDataProvider::Fetch(m_Http, "https://teedata.net/databasev2" + A.m_File, MAX_FILE);
			m_Status = "Downloading";
		}
		bool Texture(CGameClient *G, const CAsset &A, CImageInfo &Img, bool Pixel)
		{
			const int Flags = Pixel ? IGraphics::TEXLOAD_PIXEL : 0;
			auto T = G->Graphics()->LoadTextureRawMove(Img, Flags, A.m_Name.c_str());
			if(!T.IsValid() || T.IsNullTexture())
				return false;
			auto It = m_Textures.find(A.Key());
			if(It != m_Textures.end())
				G->Graphics()->UnloadTexture(&It->second);
			m_Textures[A.Key()] = T;
			m_Arrived[A.Key()] = EroMotion::Now();
			return true;
		}
		void RequestPreview(CGameClient *G, const CAsset &A, bool Detail)
		{
			const auto Key = A.Key();
			if(Detail)
			{
				for(auto &[Id, P] : m_Pending)
					P.Cancel();
				m_Pending.clear();
				m_Selected = Key;
				m_DetailBytes.clear();
				m_DetailHash.clear();
				m_Failed.erase(Key);
			}
			else if(m_Pending.size() >= 3 || m_Pending.count(Key) || m_Failed.count(Key) || m_Textures.count(Key))
				return;
			auto &P = m_Pending[Key];
			P.m_Asset = A;
			P.m_Detail = Detail;
			P.m_Job = std::make_shared<CAssetValidation>(A, std::string(), !Detail, G->Storage());
			G->Engine()->AddJob(P.m_Job);
		}

		void OpenDetail(CGameClient *G, const CAsset &A)
		{
			RequestPreview(G, A, true);
		}

		void TickPreviews(CGameClient *G)
		{
			for(auto It = m_Pending.begin(); It != m_Pending.end();)
			{
				auto &[Key, P] = *It;
				const auto &A = P.m_Asset;
				if(P.m_Detail && Key != m_Selected)
				{
					P.Cancel();
					It = m_Pending.erase(It);
					continue;
				}
				if(P.m_Request && P.m_Request->Done())
				{
					auto Bytes = Result(P.m_Request);
					P.m_Request.reset();
					if(!Bytes.empty())
					{
						P.m_Job = std::make_shared<CAssetValidation>(A, std::move(Bytes), !P.m_Detail, nullptr, P.m_Source == CPreview::THUMB);
						G->Engine()->AddJob(P.m_Job);
					}
				}
				if(P.m_Request || (P.m_Job && !P.m_Job->Done()))
				{
					++It;
					continue;
				}
				auto Job = std::move(P.m_Job);
				if(Job && Job->State() == IJob::STATE_DONE && Job->m_Valid && Texture(G, A, Job->m_Image, Job->m_Pixel))
				{
					if(P.m_Source != CPreview::DISK)
						Cache(G, std::string("ero-market/cache/") + (P.m_Source == CPreview::THUMB ? "card-" : "orig-") + A.m_Hash + ".png", Job->m_Bytes);
					if(P.m_Detail)
					{
						m_DetailHash = A.m_Hash;
						m_DetailBytes = std::move(Job->m_Bytes);
					}
					m_Pending.erase(It);
					return; // At most one texture upload per frame.
				}
				if(A.m_Local || P.m_Source == CPreview::ORIGINAL)
				{
					m_Failed.insert(Key);
					It = m_Pending.erase(It);
					continue;
				}
				const bool Thumb = !P.m_Detail && P.m_Source == CPreview::DISK && !A.m_Thumb.empty() && A.m_Thumb != A.m_File;
				P.m_Source = Thumb ? CPreview::THUMB : CPreview::ORIGINAL;
				P.m_Request = CTeeDataProvider::Fetch(m_Http, "https://teedata.net/databasev2" + (Thumb ? A.m_Thumb : A.m_File), Thumb ? 1024 * 1024 : MAX_FILE);
				++It;
			}
		}
		void StartValidation(CGameClient *G, std::string Bytes)
		{
			m_Validation = std::make_shared<CAssetValidation>(m_Downloading, std::move(Bytes));
			G->Engine()->AddJob(m_Validation);
			m_Status = "Verifying PNG";
		}
		void RecordResult(CGameClient *G)
		{
			const bool Error = m_Status == "Download failed or incompatible PNG" || m_Status == "Cannot save file" || m_Status == "Texture upload failed";
			if(Error)
				m_FailedInstall = m_Downloading.Key();
			if(!m_StageDownload)
				EroFriends::Notify(Localize(m_Status.c_str()), Error ? EroFriends::ERROR_NOTICE : m_Status == "Cancelled" || m_Status == "Existing file kept" ? EroFriends::INFO_NOTICE : EroFriends::SUCCESS_NOTICE, m_Downloading.m_Name.c_str());
			if(!m_Library.count(m_Downloading.Key()) && !m_StageDownload)
				Remember(G, m_Downloading);
			m_Results.insert(m_Results.begin(), m_Status);
			m_RetryKeys.insert(m_RetryKeys.begin(), m_StageDownload ? "" : m_Downloading.Key());
			m_History.insert(m_History.begin(), m_Downloading.m_Name + "  ·  " + Localize(m_Status.c_str()));
			if(m_History.size() > 32)
			{
				m_History.pop_back();
				m_RetryKeys.pop_back();
				m_Results.pop_back();
			}
			CJsonStringWriter History;
			History.BeginArray();
			for(size_t I = 0; I < m_History.size(); ++I)
			{
				if(m_RetryKeys[I].empty())
					History.WriteStrValue(m_History[I].c_str());
				else
				{
					History.BeginObject();
					History.WriteAttribute("key");
					History.WriteStrValue(m_RetryKeys[I].c_str());
					History.WriteAttribute("status");
					History.WriteStrValue(m_Results[I].c_str());
					History.EndObject();
				}
			}
			History.EndArray();
			Store(G->Storage(), "ero-market/history.json", History.GetOutputString());
		}
		static std::string Result(const std::shared_ptr<IHttpRequest> &R)
		{
			if(R->State() != EHttpState::DONE || R->StatusCode() != 200)
				return {};
			unsigned char *P;
			size_t N;
			R->Result(&P, &N);
			return N ? std::string((const char *)P, N) : std::string();
		}
		void Tick(CGameClient *G)
		{
			if(!m_Init)
				return;
			if(m_RestoreLocal || m_Rendered || m_Clear)
				Manage(G);
			if(!m_Rendered && m_WasVisible)
			{
				m_Selected.clear();
				DropPreviews(G);
				if(m_Catalog)
					m_Catalog->Abort();
				m_Catalog.reset();
				m_Query.clear();
			}
			if(m_Rendered && !m_Query.empty() && time_get_nanoseconds() - m_LastQuery > std::chrono::milliseconds(350))
			{
				m_LastQuery = time_get_nanoseconds();
				m_Catalog = CTeeDataProvider::Fetch(m_Http, m_Query, 1024 * 1024);
				m_Query.clear();
			}
			if(m_Catalog && m_Catalog->Done())
			{
				auto B = Result(m_Catalog);
				m_Catalog.reset();
				const bool SamePage = !B.empty() && B == m_CachedPage;
				m_CachedPage.clear();
				if(SamePage || ParsePage(B))
				{
					if(!SamePage)
						Cache(G, m_PageCache, B);
					if(m_Previous.empty() && m_Selected.empty() && !SamePage)
						DropPreviews(G);
					m_Status = "TeeData";
				}
				else
					m_Status = "Catalog unavailable. Retry or use the library.";
			}
			if(m_Download && m_Download->Done())
			{
				auto B = Result(m_Download);
				const bool Cancelled = m_Download->IsAbortRequested();
				m_Download.reset();
				if(Cancelled || B.empty())
				{
					m_Status = Cancelled ? "Cancelled" : "Download failed or incompatible PNG";
					m_PresetFailed = m_StageDownload;
					RecordResult(G);
				}
				else
					StartValidation(G, std::move(B));
			}
			if(m_Validation && m_Validation->Done())
			{
				auto Job = std::move(m_Validation);
				if(Job->State() != IJob::STATE_DONE)
					m_Status = "Cancelled";
				else if(!Job->m_Valid)
					m_Status = "Download failed or incompatible PNG";
				else if(G->Storage()->FileExists(m_Downloading.Path().c_str(), IStorage::TYPE_SAVE))
					m_Status = "Existing file kept";
				else if(!Store(G->Storage(), m_Downloading.Path(), Job->m_Bytes))
					m_Status = "Cannot save file";
				else
				{
					Remember(G, m_Downloading);
					m_Installed.insert(m_Downloading.Key());
					m_Status = "Installed";
					if(!m_StageDownload)
						ApplyValidated(G, m_Downloading, Job->m_Image);
				}
				m_PresetFailed = m_StageDownload && m_Status != "Installed";
				RecordResult(G);
			}
			if(m_Rendered)
				TickPreviews(G);
		}
	};
	CMarket Market;
	void Text(CGameClient *G, CUIRect R, const char *S, float Size, int Align = TEXTALIGN_ML)
	{
		G->Ui()->DoLabel(&R, S, Size, Align);
	}
	bool Button(CGameClient *G, CButtonContainer &Id, CUIRect R, const char *S, bool Active = false, const char *pIcon = nullptr)
	{
		R.Margin(1.5f, &R);
		float Hover = EroBrowserStyle::Feedback(G->Ui(), &Id, R);
		const auto Theme = EroBrowserStyle::Palette();
		const auto Base = EroThemes::Blend(Theme.m_Panel, Active ? Theme.m_Accent : Theme.m_Text, Active ? .34f : .05f + Hover * .07f);
		const auto OldColor = G->TextRender()->GetTextColor();
		G->TextRender()->TextColor(EroThemes::Readable(Theme.m_Text, Base));
		R.Draw(Base, IGraphics::CORNER_ALL, 4);
		if(Active)
		{
			CUIRect Marker;
			R.VSplitLeft(2.4f, &Marker, nullptr);
			Marker.HMargin(5, &Marker);
			Marker.Draw(Theme.m_Accent, IGraphics::CORNER_ALL, 1);
		}
		CUIRect Label = R;
		if(pIcon)
		{
			CUIRect Icon;
			Label.VSplitLeft(19, &Icon, &Label);
			G->TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
			Text(G, Icon, pIcon, 10, TEXTALIGN_MC);
			G->TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		}
		Text(G, Label, S, 12 * std::clamp((Label.w - 2) / std::max(1.f, G->TextRender()->TextWidth(12, S)), .55f, 1.f), pIcon ? TEXTALIGN_ML : TEXTALIGN_MC);
		G->TextRender()->TextColor(OldColor);
		return G->Ui()->DoButtonLogic(&Id, Active, &R, BUTTONFLAG_LEFT);
	}
	void Sample(CGameClient *G, const CAsset &A, CUIRect R, bool Detail)
	{
		const ColorRGBA Tint(.41f, .42f, .44f, 1);
		R.Draw4(Tint, Tint.Multiply(.80f).WithAlpha(1), ColorRGBA(.21f, .19f, .26f, 1), ColorRGBA(.19f, .18f, .24f, 1), IGraphics::CORNER_ALL, 6);
		auto It = Market.m_Textures.find(A.Key());
		if(It == Market.m_Textures.end() || Market.m_Failed.count(A.Key()))
		{
			Text(G, R, Localize(Market.m_Failed.count(A.Key()) ? "Preview failed · Retry" : "Loading"), 11, TEXTALIGN_MC);
			return;
		}
		const float U = std::min(R.h * .85f, R.w * .70f);
		const vec2 C = R.Center();
		const float T = g_Config.m_EroHomeDetail == 2 ? std::chrono::duration<float>(time_get_nanoseconds() % std::chrono::seconds(12)).count() : 0;
		auto *Gr = G->Graphics();
		auto Sprite = [&](float X, float Y, float W, float H, int Col, int Row, int NX, int NY) {
			const auto &Cat = CATEGORIES[A.m_Kind];
			const float PreviewScale = Detail ? 1.f : std::min(1.f, 512.f / std::max(A.m_Width, A.m_Height));
			const float DX = .5f / std::max(1, int(A.m_Width * PreviewScale)), DY = .5f / std::max(1, int(A.m_Height * PreviewScale));
			Gr->QuadsSetSubset(DX + float(Col) / Cat.m_Cols, DY + float(Row) / Cat.m_Rows, float(Col + NX) / Cat.m_Cols - DX, float(Row + NY) / Cat.m_Rows - DY);
			float Aspect = float(A.m_Width) * NX * Cat.m_Rows / (float(A.m_Height) * NY * Cat.m_Cols);
			float Width = std::min(W, H * Aspect), Height = Width / Aspect;
			IGraphics::CQuadItem Q(C.x + (X + (W - Width) / 2) * U, C.y + (Y + (H - Height) / 2) * U, Width * U, Height * U);
			Gr->QuadsDrawTL(&Q, 1);
		};
		if(A.m_Kind == GAME && Detail)
		{
			auto *Skin = G->m_Skins.Find(g_Config.m_ClPlayerSkin);
			if(Skin)
			{
				CTeeRenderInfo Info;
				Info.Apply(Skin);
				Info.m_Size = U * .9f;
				G->RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, 0, vec2(1, 0), C - vec2(U * .32f, 0));
			}
		}
		Gr->TextureSet(It->second);
		Gr->QuadsBegin();
		const float Fade = g_Config.m_EroQuiet || g_Config.m_EroReduceFlash ? 1.f : EroMotion::Enter(EroMotion::Now() - Market.m_Arrived.at(A.Key()), .18f);
		Gr->SetColor(1, 1, 1, Fade);
		switch(A.m_Kind)
		{
		case GAME:
		{
			int Weapon = Market.m_Weapon;
			const int Rows[] = {4, 6, 8, 1, 10, 12}, Widths[] = {4, 8, 7, 4, 8, 7}, Heights[] = {2, 2, 2, 3, 2, 3};
			if(!Detail)
			{
				for(int I = 0; I < 6; ++I)
				{
					float CW = R.w / (3 * U), CH = R.h / (2 * U);
					Sprite((I % 3 - 1.5f) * CW + .05f * CW, (I / 3 - 1.f) * CH + .06f * CH, CW * .90f, CH * .88f, 2, Rows[I], Widths[I], Heights[I]);
				}
				break;
			}
			Sprite(Detail ? -.12f : -.5f, -.15f, 1.f, float(Heights[Weapon]) / Widths[Weapon], 2, Rows[Weapon], Widths[Weapon], Heights[Weapon]);
			break;
		}
		case SKIN:
			Sprite(-.4f, -.45f, .8f, .8f, 0, 0, 3, 3);
			for(float X : {-.33f, .08f})
				Sprite(X, .18f, .43f, .22f, 6, 1, 2, 1);
			for(float X : {-.06f, .12f})
				Sprite(X, -.24f, .18f, .18f, 2 + int(T / 3) % 4, 3, 1, 1);
			break;
		case ENTITIES:
			for(int X = -2; X < 3; ++X)
				Sprite(X * .25f - .12f, .10f, .25f, .25f, 1, 0, 1, 1);
			for(int X = 0; X < 3; ++X)
				Sprite((X - 1) * .25f - .12f, -.15f, .25f, .25f, 9, 0, 1, 1);
			break;
		case PARTICLES:
			for(int I = 0; I < 6; ++I)
			{
				float P = T + I;
				Sprite(.38f * std::cos(P), .29f * std::sin(P), .25f, .25f, 2 + I % 3, 0, 1, 1);
			}
			break;
		case EMOTES: Sprite(-.42f, -.42f, .84f, .84f, Detail ? int(T / 3) % 4 : 0, 0, 1, 1); break;
		case MAPART:
		{
			float Scale = std::min(R.w / A.m_Width, R.h / A.m_Height);
			float W = Scale * A.m_Width, H = Scale * A.m_Height;
			Sprite(-W / (2 * U), -H / (2 * U), W / U, H / U, 0, 0, 1, 1);
			break;
		}
		case CURSOR: Sprite(-.42f, -.42f, .84f, .84f, 0, 0, 1, 1); break;
		}
		Gr->QuadsEnd();
		Gr->TextureClear();
	}
	bool Favorite(const CAsset &A) { return Market.m_Favorites.count(A.Key()) != 0; }
	void ToggleFavorite(CGameClient *G, const CAsset &A)
	{
		Market.m_Dirty = true;
		auto P = "ero-market/favorites/" + A.Key();
		if(Favorite(A))
		{
			if(G->Storage()->RemoveFile(P.c_str(), IStorage::TYPE_SAVE))
				Market.m_Favorites.erase(A.Key());
		}
		else
		{
			Market.Remember(G, A);
			if(Store(G->Storage(), P, "1"))
				Market.m_Favorites.insert(A.Key());
		}
	}
#include "ero_mix.inc"

	void Navigate(CGameClient *G, int View, int Kind)
	{
		if(View == Market.m_View && Kind == Market.m_Kind)
			return;
		if(Market.m_View >= 5)
			s_aMixers[Market.m_View - 5].Clear(G);
		auto &Old = Market.m_Locations[Market.m_View ? NUM_KINDS + Market.m_View - 1 : Market.m_Kind];
		Old.m_Page = Market.m_View ? Market.m_LocalPage + 1 : Market.m_Page;
		Old.m_Query = Market.m_View ? Market.m_Filter.GetString() : Market.m_Search.GetString();
		Old.m_Previous = std::move(Market.m_Previous);
		auto &Next = Market.m_Locations[View ? NUM_KINDS + View - 1 : Kind];
		if(Market.m_Catalog)
			Market.m_Catalog->Abort();
		Market.m_Query.clear();
		Market.m_Catalog.reset();
		Market.DropPreviews(G);
		Market.m_Selected.clear();
		Market.m_View = View;
		Market.m_Status.clear();
		if(View == 2 && Market.m_Source == 3)
			Market.m_Source = 0;
		Market.m_Dirty = true;
		if(View == 1 || View == 2 || View >= 4)
			Market.Scan(G);
		Market.m_Kind = Kind;
		if(View)
		{
			Market.m_LocalPage = Next.m_Page - 1;
			Market.m_Filter.Set(Next.m_Query.c_str());
			Market.m_LastFilter = Market.m_Filter.GetString();
		}
		else
		{
			Market.m_Page = Next.m_Page;
			Market.m_Search.Set(Next.m_Query.c_str());
			Market.Page(G, true);
			Market.m_Previous = std::move(Next.m_Previous);
		}
		Market.m_KeepScroll = true;
	}
	void Card(CGameClient *G, const CAsset &A, CUIRect R, int Index, bool Detail)
	{
		static CButtonContainer s_Open[PAGE_SIZE * 10], s_Install[PAGE_SIZE * 10], s_Star[PAGE_SIZE * 10];
		R.Margin(3, &R);
		static float s_Hover[PAGE_SIZE * 10]{};
		const float Target = G->Ui()->MouseHovered(&R) ? 1.f : 0.f;
		s_Hover[Index] = g_Config.m_EroHomeDetail == 2 ? s_Hover[Index] + std::clamp(Target - s_Hover[Index], -G->Client()->RenderFrameTime() / .15f, G->Client()->RenderFrameTime() / .15f) : Target;
		R.Draw(ColorRGBA(PANEL.r + .05f * s_Hover[Index], PANEL.g + .03f * s_Hover[Index], PANEL.b + .05f * s_Hover[Index], 1), IGraphics::CORNER_ALL, 7);
		R.Margin(7, &R);
		CUIRect Actions, Name, Author, Star;
		R.HSplitBottom(22, &R, &Actions);
		R.HSplitBottom(17, &R, &Author);
		R.HSplitBottom(21, &R, &Name);
		if(Detail)
		{
			CUIRect Atlas;
			R.VSplitMid(&Atlas, &R, 5);
			Atlas.Draw(ColorRGBA(.33f, .34f, .36f, 1), IGraphics::CORNER_ALL, 4);
			auto It = Market.m_Textures.find(A.Key());
			if(It != Market.m_Textures.end())
			{
				auto *Gr = G->Graphics();
				float Scale = std::min(Atlas.w / A.m_Width, Atlas.h / A.m_Height);
				Gr->TextureSet(It->second);
				Gr->QuadsBegin();
				Gr->QuadsSetSubset(0, 0, 1, 1);
				Gr->SetColor(1, 1, 1, 1);
				IGraphics::CQuadItem Q(Atlas.Center().x, Atlas.Center().y, A.m_Width * Scale, A.m_Height * Scale);
				Gr->QuadsDraw(&Q, 1);
				Gr->QuadsEnd();
				Gr->TextureClear();
			}
		}
		Sample(G, A, R, Detail);
		bool Installed = Market.m_Installed.count(A.Key()) != 0;
		Actions.VSplitRight(34, &Actions, &Star);
		if(Button(G, s_Star[Index], Star, Favorite(A) ? "★" : "☆"))
		{
			const bool WasFavorite = Favorite(A);
			ToggleFavorite(G, A);
			if(WasFavorite == Favorite(A))
				EroFriends::Notify(Localize("Cannot save file"), EroFriends::ERROR_NOTICE, A.m_Name.c_str());
			else
				EroFriends::Notify(Localize(WasFavorite ? "Removed from favorites" : "Added to favorites"), EroFriends::SUCCESS_NOTICE, A.m_Name.c_str());
		}
		const bool Active = Market.Active(A);
		if(Button(G, s_Install[Index], Actions, Market.Busy() && Market.m_Downloading.Key() == A.Key() ? Localize("Installing") :
			Market.m_FailedInstall == A.Key() ? Localize("Retry") : Active ? Localize("In use") : Installed ? Localize("Apply") :
												  Localize("Install"),
			   Active))
		{
			if(A.m_Local || (Installed && Market.m_View != 0))
				Market.Apply(G, A);
			else
				Market.Install(G, A);
		}
		G->TextRender()->TextColor(INK);
		Text(G, Name, A.m_Name.c_str(), 14);
		G->TextRender()->TextColor(MUTED);
		char aInfo[224];
		str_format(aInfo, sizeof(aInfo), "%s  ·  %.0f KiB", A.m_Local ? Localize("Local files") : A.m_Author.c_str(), A.m_Size / 1024.f);
		Text(G, Author, aInfo, 10);
		G->TextRender()->TextColor(G->TextRender()->DefaultTextColor());
		if((!Detail || Market.m_Failed.count(A.Key())) && G->Ui()->DoButtonLogic(&s_Open[Index], 0, &R, BUTTONFLAG_LEFT))
		{
			if(!Market.m_Failed.erase(A.Key()) || Detail || Market.m_Textures.count(A.Key()))
				Market.OpenDetail(G, A);
			else
				Market.RequestPreview(G, A, false);
		}
	}
} // namespace

static void ContinuePreset(CGameClient *G);
namespace
{
	std::string LastServer, LastTitle, LastMap;
	bool WasOnline;
}
void EroMarketTick(CGameClient *G)
{
	if(EroSession::Online && (!WasOnline || LastServer != EroSession::Server || LastMap != EroSession::LastMap || LastTitle != G->Client()->ServerInfo().m_aName))
	{
		LastServer = EroSession::Server;
		LastMap = EroSession::LastMap;
		LastTitle = G->Client()->ServerInfo().m_aName;
		str_copy(EroSession::Title, LastTitle.c_str());
		EroSession::Dirty = true;
	}
	WasOnline = EroSession::Online;
	Market.Init(G);
	Market.Tick(G);
	if(!Market.m_Rendered && Market.m_WasVisible && Market.m_View >= 5)
		s_aMixers[Market.m_View - 5].Clear(G);
	Market.m_WasVisible = Market.m_Rendered;
	Market.m_Rendered = false;
	ContinuePreset(G);
}
void EroMarketShutdown(CGameClient *G)
{
	for(auto &Mixer : s_aMixers)
		Mixer.Clear(G);
	if(Market.m_Scan)
		Market.m_Scan->Abort();
	if(Market.m_CacheScan)
		Market.m_CacheScan->Abort();
	for(auto &R : {Market.m_Catalog, Market.m_Download})
		if(R)
			R->Abort();
	if(Market.m_Validation)
	{
		Market.m_Validation->Abort();
		Market.m_Validation.reset();
	}
	Market.DropPreviews(G);
	if(Market.m_BackdropTexture.IsValid())
		G->Graphics()->UnloadTexture(&Market.m_BackdropTexture);
}
bool EroMarketHasBackdrop()
{
	return Market.m_BackdropTexture.IsValid();
}

void EroMarketBackdrop(CGameClient *G, CUIRect R)
{
	if(!Market.m_BackdropTexture.IsValid())
		return;
	auto *Gr = G->Graphics();
	float Fill = std::max(R.w / Market.m_BackdropWidth, R.h / Market.m_BackdropHeight);
	float U = R.w / (Fill * Market.m_BackdropWidth), V = R.h / (Fill * Market.m_BackdropHeight);
	Gr->TextureSet(Market.m_BackdropTexture);
	Gr->QuadsBegin();
	Gr->SetColor(1, 1, 1, 1);
	Gr->QuadsSetSubset((1 - U) / 2, (1 - V) / 2, (1 + U) / 2, (1 + V) / 2);
	IGraphics::CQuadItem Quad(R.x, R.y, R.w, R.h);
	Gr->QuadsDrawTL(&Quad, 1);
	Gr->QuadsEnd();
	Gr->TextureClear();
}
static void ClearBackdrop(CGameClient *G)
{
	if(Market.m_BackdropTexture.IsValid())
		G->Graphics()->UnloadTexture(&Market.m_BackdropTexture);
	Market.m_Backdrop.clear();
	G->Storage()->RemoveFile("ero-market/backdrop", IStorage::TYPE_SAVE);
}
static void RemoveDownload(CGameClient *G, const CAsset &A);

static void DownloadBar(CGameClient *G, CUIRect Footer)
{
	CUIRect Cancel;
	Footer.VSplitRight(135, &Footer, &Cancel);
	if(Market.Busy())
	{
		char aStatus[192];
		str_format(aStatus, sizeof(aStatus), "%s   %d%%", Market.m_Downloading.m_Name.c_str(), Market.m_Download ? std::clamp(int(Market.m_Download->Progress()), 0, 100) : 100);
		const auto Theme = EroThemes::Current();
		CUIRect Progress;
		Footer.HSplitBottom(3, &Footer, &Progress);
		Progress.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 1);
		Progress.w *= Market.m_Download ? std::clamp(Market.m_Download->Progress() / 100.f, 0.f, 1.f) : 1.f;
		Progress.Draw(Theme.m_Accent, IGraphics::CORNER_ALL, 1);
		Text(G, Footer, aStatus, 12);
		static CButtonContainer s_Cancel;
		if(Button(G, s_Cancel, Cancel, Localize("Cancel download"), true))
		{
			if(Market.m_Download)
				Market.m_Download->Abort();
			else
				Market.m_Validation->Abort();
		}
	}
}

void EroMarketRender(CGameClient *G, IHttp *Http, CUIRect View)
{
	bool First = !Market.m_Http;
	Market.Init(G);
	Market.m_Http = Http;
	if(First)
	{
		Market.ScanCache(G);
		Market.m_View = EroMemory::Index(EroMemory::MARKET_VIEW, 7);
		Market.m_Kind = EroMemory::Index(EroMemory::MARKET_KIND, NUM_KINDS - 1);
		Market.m_LocalPage = EroMemory::Index(EroMemory::MARKET_LOCAL, 10000);
		Market.m_Page = 1 + EroMemory::Index(EroMemory::MARKET_PAGE, 9999);
		Market.m_Category = EroMemory::Index(EroMemory::MARKET_FILTER, NUM_KINDS) - 1;
		Market.m_Source = EroMemory::Index(EroMemory::MARKET_SOURCE, Market.m_View == 2 ? 2 : 3);
		Market.m_Order = EroMemory::Index(EroMemory::MARKET_ORDER, 3);
		Market.m_Popular = EroMemory::Flag(47);
		if(Market.m_View == 1 || Market.m_View == 2 || Market.m_View >= 4)
			Market.Scan(G);
	}
	EroMemory::CScope Memory(56 + Market.m_View);
	const auto MenuPalette = EroBrowserStyle::Palette();
	Market.m_Rendered = true;
	if((First && !Market.m_View) || (!Market.m_WasVisible && !Market.m_View && Market.m_Selected.empty() && (Market.m_Items.empty() || time_get_nanoseconds() - Market.m_LastQuery > std::chrono::minutes(5))))
		Market.Page(G, true);
	View.Draw(MenuPalette.m_Back, IGraphics::CORNER_ALL, 8);
	View.Margin(10, &View);
	CUIRect Head, Bar, Footer, Side;
	View.HSplitTop(31, &Head, &View);
	Sakura::Blossom(vec2(Head.x + 12, Head.Center().y), 10);
	Head.VSplitLeft(30, nullptr, &Head);
	static int s_Size = -1;
	static bool s_Auto = true;
	static int s_Ribbon = -1;
	if(s_Ribbon < 0)
		s_Ribbon = Read(G->Storage(), "ero-market/mix-ribbon", 1) == "1";
	if(s_Size < 0)
	{
		const auto Choice = Read(G->Storage(), "ero-market/grid", 2);
		s_Size = Choice.size() == 2 && Choice[0] >= '0' && Choice[0] <= '2' ? Choice[0] - '0' : 1;
		s_Auto = Choice.size() != 2 || Choice[1] != '0';
	}
	auto SaveGrid = [&]() { Store(G->Storage(), "ero-market/grid", std::to_string(s_Size) + (s_Auto ? "1" : "0")); };
	static CButtonContainer s_SizeId, s_Mode;
	CUIRect Size, Mode;
	Head.VSplitRight(83, &Head, &Mode);
	Head.VSplitRight(88, &Head, &Size);
	if(Button(G, s_SizeId, Size, Localize(s_Size == 0 ? "Compact" : s_Size == 1 ? "Medium" :
										      "Large")))
	{
		s_Size = (s_Size + 1) % 3;
		SaveGrid();
	}
	if(Market.m_View >= 5)
	{
		if(Button(G, s_Mode, Mode, Localize(s_Ribbon ? "Filmstrip" : "Grid")))
		{
			s_Ribbon ^= 1;
			Store(G->Storage(), "ero-market/mix-ribbon", std::to_string(s_Ribbon));
		}
	}
	else if(Button(G, s_Mode, Mode, Localize(s_Auto ? "Scroll" : "Pages")))
	{
		s_Auto = !s_Auto;
		SaveGrid();
		if(!s_Auto && !Market.m_View && !Market.m_Previous.empty())
			Market.Page(G, true);
	}
	Text(G, Head, "Ero Market 3.0", 19);
	if(g_Config.m_Debug)
	{
		static int64_t Last = 0;
		if(time_get() - Last > time_freq() * 2)
		{
			Last = time_get();
			log_info("ero-market", "Preview textures: %d; renderer textures: %llu KiB", (int)Market.m_Textures.size(), (unsigned long long)(G->Graphics()->TextureMemoryUsage() / 1024));
		}
	}
	View.HSplitBottom(24, &View, &Footer);
	if(Market.Busy())
		DownloadBar(G, Footer);
	else
		Text(G, Footer, Market.m_Catalog ? Localize("Loading") : Market.m_Scan ? Localize("Indexing local files") : Localize(Market.m_Status.c_str()), 12);
	View.VSplitLeft(std::min(104.f, View.w * .19f), &Side, &View);
	View.VSplitLeft(6, nullptr, &View);
	Side.Draw(MenuPalette.m_Panel, IGraphics::CORNER_ALL, 6);
	Side.Margin(4, &Side);
	const char *apIcons[] = {FontIcon::DICE_ONE, FontIcon::USER, FontIcon::LAYER_GROUP, FontIcon::STAR, FontIcon::HEART, FontIcon::IMAGE, FontIcon::MAP};
	const float SidePitch = std::min(27.f, (Side.h - 12) / (NUM_KINDS + 7));
	static CButtonContainer s_Categories[NUM_KINDS], s_Sections[7];
	for(int I = 0; I < NUM_KINDS; ++I)
	{
		Side.HSplitTop(SidePitch, &Bar, &Side);
		if(Button(G, s_Categories[I], Bar, Localize(CATEGORIES[I].m_pLabel), Market.m_View == 0 && Market.m_Kind == I, apIcons[I]))
		{
			Navigate(G, 0, I);
		}
	}
	Side.HSplitTop(12, nullptr, &Side);
	const char *Labels[] = {"Library", "Favorites", "Downloads", "Collections", "My GameSkin", "My particles", "My Tee"};
	for(int I = 0; I < 7; ++I)
	{
		Side.HSplitTop(SidePitch, &Bar, &Side);
		if(Button(G, s_Sections[I], Bar, Localize(Labels[I]), Market.m_View == I + 1))
			Navigate(G, I + 1, Market.m_Kind);
	}
	EroMemory::Values[EroMemory::MARKET_VIEW] = Market.m_View;
	EroMemory::Values[EroMemory::MARKET_KIND] = Market.m_Kind;
	EroMemory::Values[EroMemory::MARKET_FILTER] = Market.m_Category + 1;
	EroMemory::Values[EroMemory::MARKET_SOURCE] = Market.m_Source;
	EroMemory::Values[EroMemory::MARKET_ORDER] = Market.m_Order;
	EroMemory::Values[EroMemory::MARKET_PAGE] = !Market.m_View && Market.m_Search.IsEmpty() && !s_Auto ? Market.m_Page - 1 : 0;
	EroMemory::Set(47, Market.m_Popular);
	if(Market.m_View >= 5)
	{
		RenderMixer(G, View, Market.m_View - 5, s_Size, s_Ribbon);
		return;
	}
	EroMemory::CScope::Select(Market.m_View ? 28 + Market.m_View - 1 : 56 + Market.m_Kind);
	if(Market.m_View == 3)
	{
		static CButtonContainer s_Limit, s_Clear, s_Retry[32], s_ResetHistory;
		static int64_t s_ConfirmUntil = 0;
		const bool Confirm = s_ConfirmUntil > time_get();
		CUIRect Limit, Clear;
		char aInfo[160];
		View.HSplitTop(28, &Bar, &View);
		Bar.VSplitRight(112, &Bar, &Clear);
		Bar.VSplitRight(104, &Bar, &Limit);
		str_format(aInfo, sizeof(aInfo), Localize("Cache · %.1f MiB"), double(Market.m_CacheBytes) / 1048576.);
		Text(G, Bar, Market.m_CacheReady ? aInfo : Localize("Loading"), 13);
		str_format(aInfo, sizeof(aInfo), Localize("Limit %d MiB"), Market.m_Limit);
		if(Button(G, s_Limit, Limit, aInfo))
		{
			const int Next = Market.m_Limit == 0 ? 16 : Market.m_Limit == 16 ? 64 : Market.m_Limit == 64 ? 256 : 0;
			if(Store(G->Storage(), "ero-market/cache-limit", std::to_string(Next)))
				Market.m_Limit = Next;
			else
				Market.m_Status = "Cannot save file";
		}
		if(Button(G, s_Clear, Clear, Localize(Confirm ? "Confirm" : "Clear cache")) && Market.m_CacheReady)
		{
			if(Confirm)
			{
				Market.m_Clear = true;
				Market.m_CacheError = false;
			}
			s_ConfirmUntil = Confirm ? 0 : time_get() + 5 * time_freq();
		}
		View.HSplitTop(20, &Bar, &View);
		Text(G, Bar, Localize("Only cached previews and pages are removed. Installed files stay."), 10);
		View.HSplitTop(26, &Bar, &View);
		Bar.VSplitRight(120, &Bar, &Clear);
		Text(G, Bar, Localize("Download history"), 14);
		if(Button(G, s_ResetHistory, Clear, Localize("Clear history")) && Store(G->Storage(), "ero-market/history.json", "[]"))
		{
			Market.m_History.clear();
			Market.m_RetryKeys.clear();
			Market.m_Results.clear();
		}
		static CScrollRegion s_HistoryScroll;
		s_HistoryScroll.Begin(&View);
		if(Market.m_History.empty())
			Text(G, View, Localize("No downloads yet"), 13, TEXTALIGN_MC);
		for(size_t I = 0; I < Market.m_History.size(); ++I)
		{
			View.HSplitTop(25, &Bar, &View);
			if(!s_HistoryScroll.AddRect(Bar))
				continue;
			auto It = Market.m_Library.find(Market.m_RetryKeys[I]);
			if(It != Market.m_Library.end() && !Market.Busy() && !Market.m_Installed.count(It->first))
			{
				CUIRect Retry;
				Bar.VSplitRight(95, &Bar, &Retry);
				if(Button(G, s_Retry[I], Retry, Localize("Retry")))
					Market.Install(G, It->second);
			}
			SLabelProperties Props;
			Props.m_MaxWidth = Bar.w - 3;
			Props.m_EllipsisAtEnd = true;
			G->Ui()->DoLabel(&Bar, Market.m_History[I].c_str(), 12, TEXTALIGN_ML, Props);
		}
		s_HistoryScroll.End();
		return;
	}
	if(Market.m_View == 4)
	{
		EroPresetPanel(G, View);
		return;
	}
	std::vector<CAsset> Local;
	if(!Market.m_View)
	{
		CUIRect Search, Find, Sort, Refresh;
		View.HSplitTop(29, &Bar, &View);
		Bar.VSplitRight(32, &Bar, &Refresh);
		Bar.VSplitRight(84, &Bar, &Sort);
		Bar.VSplitRight(75, &Search, &Find);
		Market.m_Search.SetEmptyText(Localize("Search"));
		static std::string LastInput;
		static int LastKind = -1;
		static std::chrono::nanoseconds SearchAt{};
		if(LastKind != Market.m_Kind)
		{
			LastKind = Market.m_Kind;
			LastInput = Market.m_Search.GetString();
			SearchAt = {};
		}
		G->Ui()->DoEditBox(&Market.m_Search, &Search, 12, IGraphics::CORNER_ALL, {}, &SECONDARY);
		if(LastInput != Market.m_Search.GetString())
		{
			LastInput = Market.m_Search.GetString();
			SearchAt = time_get_nanoseconds() + std::chrono::milliseconds(450);
		}
		if(SearchAt.count() && time_get_nanoseconds() >= SearchAt)
		{
			SearchAt = {};
			Market.m_Page = 1;
			Market.Page(G, true);
		}
		static CButtonContainer s_Find, s_Sort, s_Refresh;
		if(Button(G, s_Refresh, Refresh, "↻"))
		{
			SearchAt = {};
			Market.Page(G, true);
		}
		if(Button(G, s_Find, Find, Localize("Search")) || (Market.m_Search.IsActive() && G->Ui()->ConsumeHotkey(CUi::HOTKEY_ENTER)))
		{
			SearchAt = {};
			Market.m_Page = 1;
			Market.Page(G, true);
		}
		if(Button(G, s_Sort, Sort, Market.m_Popular ? Localize("Downloads") : Localize("Newest")))
		{
			SearchAt = {};
			Market.m_Popular = !Market.m_Popular;
			Market.m_Page = 1;
			Market.Page(G, true);
		}
	}
	else
	{
		static CButtonContainer s_Kind, s_Source, s_Order, s_Refresh, s_Reset;
		CUIRect Refresh, Reset, Kind, Source;
		View.HSplitTop(26, &Bar, &View);
		Bar.VSplitRight(32, &Bar, &Refresh);
		Bar.VSplitRight(62, &Bar, &Reset);
		Market.m_Filter.SetEmptyText(Localize("Name or author"));
		G->Ui()->DoEditBox(&Market.m_Filter, &Bar, 12, IGraphics::CORNER_ALL, {}, &SECONDARY);
		bool Changed = Market.m_LastFilter != Market.m_Filter.GetString();
		if(Button(G, s_Refresh, Refresh, "↻"))
		{
			Market.Scan(G, true);
			Changed = true;
		}
		if(Button(G, s_Reset, Reset, Localize("Reset")))
		{
			Market.m_Filter.Clear();
			Market.m_Category = -1;
			Market.m_Source = Market.m_Order = 0;
			Changed = true;
		}
		View.HSplitTop(25, &Bar, &View);
		Bar.VSplitLeft(Bar.w / 3, &Kind, &Bar);
		Bar.VSplitMid(&Source, &Bar);
		const char *apSources[] = {"All sources", "Local files", "TeeData", "Favorites"};
		const char *apOrder[] = {"A → Z", "Z → A", "Smallest first", "Author"};
		if(Button(G, s_Kind, Kind, Localize(Market.m_Category < 0 ? "All categories" : CATEGORIES[Market.m_Category].m_pLabel)))
		{
			Market.m_Category = (Market.m_Category + 2) % (NUM_KINDS + 1) - 1;
			Changed = true;
		}
		if(Button(G, s_Source, Source, Localize(apSources[Market.m_Source])))
		{
			Market.m_Source = (Market.m_Source + 1) % (Market.m_View == 2 ? 3 : 4);
			Changed = true;
		}
		if(Button(G, s_Order, Bar, Localize(apOrder[Market.m_Order])))
		{
			Market.m_Order = (Market.m_Order + 1) % 4;
			Changed = true;
		}
		if(Changed)
		{
			Market.m_LocalPage = 0;
			Market.m_Dirty = true;
			Market.m_Selected.clear();
			Market.DropPreviews(G);
		}
		Market.Filter();
	}
	if(!Market.m_View && !Market.m_Previous.empty())
	{
		Local = Market.m_Previous;
		Local.insert(Local.end(), Market.m_Items.begin(), Market.m_Items.end());
	}
	const auto &List = Market.m_View ? Market.m_Filtered : !Market.m_Previous.empty() ? Local : Market.m_Items;
	if(!Market.m_Selected.empty())
	{
		auto It = std::find_if(List.begin(), List.end(), [](const CAsset &A) { return A.Key() == Market.m_Selected; });
		if(It != List.end())
		{
			View.HSplitTop(25, &Bar, &View);
			static CButtonContainer s_Back;
			if(Button(G, s_Back, Bar, Localize("Back")))
				Market.m_Selected.clear();
			View.HSplitBottom(28, &View, &Bar);
			CUIRect Source;
			Bar.HSplitTop(14, &Source, &Bar);
			Text(G, Source, It->m_Local ? It->Path().c_str() : ("teedata.net/databasev2" + It->m_File).c_str(), 10);
			Text(G, Bar, It->m_Local ? Localize("Local files") : "TeeData  ·  creativecommons.org/licenses/by/4.0/", 10);
			if(!It->m_Local && Market.m_Installed.count(It->Key()))
			{
				static CButtonContainer s_Remove;
				static std::string s_Key;
				static int64_t s_Until = 0;
				CUIRect Remove;
				View.HSplitBottom(23, &View, &Remove);
				const bool Confirm = s_Key == It->Key() && time_get() < s_Until;
				if(Button(G, s_Remove, Remove, Localize(Confirm ? "Confirm delete" : "Remove download"), Confirm))
				{
					if(!Confirm)
					{
						s_Key = It->Key();
						s_Until = time_get() + time_freq() * 5;
					}
					else
					{
						s_Key.clear();
						RemoveDownload(G, *It);
						return;
					}
				}
			}
			if(Market.Active(*It))
			{
				CUIRect Reset;
				View.HSplitBottom(22, &View, &Reset);
				static CButtonContainer s_Reset;
				if(Button(G, s_Reset, Reset, Localize("Restore default")))
				{
					switch(It->m_Kind)
					{
					case MAPART: ClearBackdrop(G); break;
					case GAME:
						G->LoadGameSkin("default");
						str_copy(g_Config.m_ClAssetGame, "default");
						break;
					case PARTICLES:
						G->LoadParticlesSkin("default");
						str_copy(g_Config.m_ClAssetParticles, "default");
						break;
					case ENTITIES:
						G->m_MapImages.ChangeEntitiesPath("default");
						str_copy(g_Config.m_ClAssetsEntities, "default");
						break;
					case EMOTES:
						G->LoadEmoticonsSkin("default");
						str_copy(g_Config.m_ClAssetEmoticons, "default");
						break;
					case SKIN:
						str_copy(g_Config.m_ClPlayerSkin, "default");
						if(G->Client()->State() == IClient::STATE_ONLINE)
							G->SendInfo(false);
						break;
					case CURSOR:
					{
						auto T = G->Graphics()->LoadTexture("gui_cursor.png", IStorage::TYPE_ALL);
						if(T.IsValid() && !T.IsNullTexture())
						{
							auto &Old = g_pData->m_aImages[IMAGE_CURSOR].m_Id;
							G->Graphics()->UnloadTexture(&Old);
							Old = T;
							Market.m_Cursor.clear();
							G->Storage()->RemoveFile("ero-market/cursor", IStorage::TYPE_SAVE);
						}
						break;
					}
					}
				}
			}
			if(It->m_Kind == GAME)
			{
				CUIRect Weapons, Pick;
				View.HSplitBottom(22, &View, &Weapons);
				const float Step = Weapons.w / 6;
				static CButtonContainer s_WeaponIds[6];
				const char *Names[] = {"Pistol", "Shotgun", "Grenade", "Hammer", "Ninja", "Laser"};
				for(int I = 0; I < 6; ++I)
				{
					Weapons.VSplitLeft(Step, &Pick, &Weapons);
					if(Button(G, s_WeaponIds[I], Pick, Localize(Names[I]), I == Market.m_Weapon))
						Market.m_Weapon = I;
				}
			}
			Card(G, *It, View, 0, true);
			return;
		}
	}
	CUIRect Pager;
	View.HSplitBottom(26, &View, &Pager);

	int Total = Market.m_View ? int(List.size()) : Market.m_Total;
	int Pages = std::max(1, Total / PAGE_SIZE + (Total % PAGE_SIZE != 0));
	if(Market.m_View && (Total || !Market.m_Scan))
	{
		Market.m_LocalPage = std::min(Market.m_LocalPage, Pages - 1);
		EroMemory::Values[EroMemory::MARKET_LOCAL] = Market.m_LocalPage;
	}
	int Page = Market.m_View ? Market.m_LocalPage + 1 : Market.m_Page;
	CUIRect Prev, Next;
	Pager.VSplitLeft(45, &Prev, &Pager);
	Pager.VSplitRight(45, &Pager, &Next);
	char aPage[120];
	if(Market.m_View)
		str_format(aPage, sizeof(aPage), "%s · %d     %d / %d", Localize("Library"), Total, Page, Pages);
	else
		str_format(aPage, sizeof(aPage), "TeeData  ·  CC BY 4.0      %d / %d", Page, Pages);
	Text(G, Pager, aPage, 11, TEXTALIGN_MC);
	static CButtonContainer s_Prev, s_Next;
	int Step = 0;
	if(Button(G, s_Prev, Prev, "‹") && Page > 1)
		Step = -1;
	if(Button(G, s_Next, Next, "›") && Page < Pages)
		Step = 1;
	if(Step)
	{
		if(Market.m_View)
		{
			Market.m_LocalPage += Step;
			Market.DropPreviews(G);
		}
		else
		{
			Market.m_Page += Step;
			Market.Page(G, true);
		}
		return;
	}
	if(List.empty())
	{
		if(!Market.m_View && !Market.m_Catalog && Market.m_Query.empty() && Market.m_Status == "Catalog unavailable. Retry or use the library.")
		{
			static CButtonContainer s_Retry;
			View.HSplitTop(28, &Bar, nullptr);
			if(Button(G, s_Retry, Bar, Localize("Retry")))
				Market.Page(G, true);
		}
		else if(!Market.m_Catalog && Market.m_Query.empty() && !Market.m_Scan)
			Text(G, View, Localize(Market.m_View == 1 ? "No matching resources" : Market.m_View == 2 ? "No favorites yet" :
														    "No matching resources"),
				14, TEXTALIGN_MC);
		return;
	}
	static CScrollRegion s_Grids[NUM_KINDS + 4];
	auto &s_GridScroll = s_Grids[Market.m_View ? NUM_KINDS + Market.m_View - 1 : Market.m_Kind];
	EroMemory::CScope GridMemory(Market.m_View ? 56 + Market.m_View : Market.m_Kind < 6 ? 56 : 61);
	if(!Market.m_View)
		EroMemory::CScope::Next = Market.m_Kind % 6;
	auto Params = EroBrowserStyle::ScrollStyle();
	Params.m_ScrollUnit = 40;
	Params.m_ScrollbarThickness = 8;
	Params.m_ScrollbarMargin = 1;
	CUIRect GridArea = View;
	static int LastPage = -1;
	static std::string LastQuery;
	const std::string Query = Market.m_View ? Market.m_Filter.GetString() : Market.m_Search.GetString();
	if(LastPage != Page || LastQuery != Query || Market.m_KeepScroll)
	{
		if(!Market.m_KeepScroll)
			s_GridScroll.Reset();
		LastPage = Page;
		LastQuery = Query;
		Market.m_KeepScroll = false;
	}
	bool LastVisible = false;
	s_GridScroll.Begin(&View, &Params);
	int Start = Market.m_View ? Market.m_LocalPage * PAGE_SIZE : 0;
	const int Cols = std::clamp(int(View.w / (105.f + 24 * s_Size)), 3, 5);
	const float W = View.w / Cols, H = 108.f + 15 * s_Size;
	std::set<std::string> Visible;
	const int Count = Market.m_View ? PAGE_SIZE : int(List.size());
	for(int I = 0; I < Count && Start + I < int(List.size()); ++I)
	{
		const auto &A = List[Start + I];
		CUIRect R{View.x + W * (I % Cols), View.y + H * (I / Cols), W, H};
		if(!s_GridScroll.AddRect(R))
			continue;
		Visible.insert(A.Key());
		if(I == Count - 1)
			LastVisible = true;
		if(Market.m_Selected.empty())
			Market.RequestPreview(G, A, false);
		Card(G, A, R, I, false);
	}
	s_GridScroll.End();
	for(auto It = Market.m_Textures.begin(); It != Market.m_Textures.end();)
	{
		if(!Visible.count(It->first))
		{
			G->Graphics()->UnloadTexture(&It->second);
			Market.m_Arrived.erase(It->first);
			It = Market.m_Textures.erase(It);
		}
		else
			++It;
	}
	for(auto It = Market.m_Pending.begin(); It != Market.m_Pending.end();)
	{
		if(!Visible.count(It->first) && !It->second.m_Detail)
		{
			It->second.Cancel();
			It = Market.m_Pending.erase(It);
		}
		else
			++It;
	}
	if(s_Auto && LastVisible && !Market.m_View && !Market.m_Catalog && Market.m_Query.empty() && Page < Pages && G->Ui()->MouseHovered(&GridArea) && G->Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN))
	{
		++Market.m_Page;
		Market.Page(G, true, true);
	}
}

namespace
{
	struct CPreset
	{
		std::array<std::string, 8> m_Names;
		std::vector<CAsset> m_Assets;
		std::string m_Background, m_Art, m_Title, m_LegacyLayout;
		std::optional<EroExperience::CVisualValues> m_Visuals;
		unsigned m_Color{};
		int m_Theme{};
	};
	std::optional<CPreset> PendingPreset;
	int PresetSlot;
	std::string SlotPath() { return "ero-market/preset-" + std::to_string(PresetSlot) + ".json"; }
	bool SafeName(const std::string &S)
	{
		return S.empty() || (S.size() < 50 && str_utf8_check(S.c_str()) && str_valid_filename(S.c_str()) && S.find_first_of(".;") == std::string::npos);
	}
	std::string SerializePreset(const CPreset &P)
	{
		CJsonStringWriter W;
		W.BeginObject();
		W.WriteAttribute("eroPreset");
		W.WriteIntValue(1);
		W.WriteAttribute("title");
		W.WriteStrValue(P.m_Title.c_str());
		if(P.m_Visuals)
		{
			W.WriteAttribute("visuals");
			W.BeginArray();
			for(int V : *P.m_Visuals)
				W.WriteIntValue(V);
			W.EndArray();
		}
		if(!P.m_LegacyLayout.empty())
		{
			W.WriteAttribute("layoutV1");
			W.WriteStrValue(P.m_LegacyLayout.c_str());
		}
		W.WriteAttribute("theme");
		W.WriteIntValue(P.m_Theme);
		W.WriteAttribute("color");
		W.WriteStrValue(std::to_string(P.m_Color).c_str());
		W.WriteAttribute("mapArt");
		W.WriteStrValue(P.m_Art.c_str());
		W.WriteAttribute("background");
		W.WriteStrValue(P.m_Background.c_str());
		W.WriteAttribute("names");
		W.BeginArray();
		for(const auto &N : P.m_Names)
			W.WriteStrValue(N.c_str());
		W.EndArray();
		W.WriteAttribute("assets");
		W.BeginArray();
		for(const auto &A : P.m_Assets)
			if(!A.m_Local)
				W.WriteStrValue(Serialize(A).c_str());
		W.EndArray();
		for(const auto &A : P.m_Assets)
			if(A.m_Local && (A.m_Kind == CURSOR || A.m_Kind == MAPART))
			{
				W.WriteAttribute(A.m_Kind == CURSOR ? "cursorFile" : "artFile");
				W.WriteStrValue(A.m_Name.c_str());
			}
		W.EndObject();
		return W.GetOutputString();
	}

	CPreset Capture(const char *pTitle)
	{
		CPreset P;
		P.m_Title = pTitle;
		P.m_Theme = g_Config.m_TcMenuTheme;
		P.m_Color = g_Config.m_UiColor;
		P.m_Background = g_Config.m_ClMenuMap;
		P.m_Art = Market.m_Backdrop;
		P.m_Visuals = EroExperience::CollectionVisuals();
		P.m_Names = {g_Config.m_ClAssetGame, g_Config.m_ClPlayerSkin, g_Config.m_ClAssetsEntities, g_Config.m_ClAssetParticles, g_Config.m_ClAssetEmoticons, Market.m_Cursor, g_Config.m_ClAssetHud, g_Config.m_ClAssetExtras};
		std::set<int> Saved;
		for(const auto &[Key, A] : Market.m_Library)
			if(Market.Active(A) && Saved.insert(A.m_Kind).second)
				P.m_Assets.push_back(A);
		return P;
	}

	bool ParsePreset(const std::string &B, CPreset &P, bool Portable = false)
	{
		if(B.empty() || B.size() > 32768 || B.find('\0') != std::string::npos)
			return false;
		Json J(JsonParse(B.data(), B.size()), json_value_free);
		if(!J || J->type != json_object || Number(*J, "eroPreset") != 1)
			return false;
		auto &Ns = (*J)["names"], &As = (*J)["assets"];
		if(Ns.type != json_array || Ns.u.array.length != 8 || As.type != json_array || As.u.array.length > NUM_KINDS)
			return false;
		if((*J)["layoutV1"].type != json_none)
		{
			P.m_LegacyLayout = Field(*J, "layoutV1");
			// Retain inert metadata for canonical round trips of internal preview packs.
			if(P.m_LegacyLayout.empty() || P.m_LegacyLayout.size() >= 128 || P.m_LegacyLayout.find_first_not_of("0123456789,;-") != std::string::npos)
				return false;
		}
		P.m_Title = Field(*J, "title");
		if(!SafeName(P.m_Title) || P.m_Title.size() >= 48)
			return false;
		const auto &Visuals = (*J)["visuals"];
		if(Visuals.type != json_none)
		{
			EroExperience::CVisualValues Values;
			if(Visuals.type != json_array || Visuals.u.array.length != Values.size())
				return false;
			for(int I = 0; I < int(Values.size()); ++I)
			{
				if(Visuals[I].type != json_integer || Visuals[I].u.integer < 0 || Visuals[I].u.integer > 10000)
					return false;
				Values[I] = int(Visuals[I].u.integer);
			}
			if(!EroExperience::ValidVisuals(Values))
				return false;
			P.m_Visuals = Values;
		}
		P.m_Art = Field(*J, "mapArt");
		if(!SafeName(P.m_Art))
			return false;
		P.m_Theme = Number(*J, "theme");
		P.m_Background = Field(*J, "background");
		if(P.m_Theme < 0 || P.m_Theme > 25 || !SafeName(P.m_Background))
			return false;
		auto Color = Field(*J, "color");
		if(Color.empty() || Color.size() > 10 || Color.find_first_not_of("0123456789") != std::string::npos)
			return false;
		auto Value = std::strtoull(Color.c_str(), nullptr, 10);
		if(Value > UINT32_MAX)
			return false;
		P.m_Color = (unsigned)Value;
		for(int I = 0; I < 8; ++I)
		{
			if(Ns[I].type != json_string)
				return false;
			P.m_Names[I] = (const char *)Ns[I];
			if(P.m_Names[I].size() != Ns[I].u.string.length || !SafeName(P.m_Names[I]) || (I == SKIN && P.m_Names[I].size() >= 24))
				return false;
		}
		bool Seen[NUM_KINDS] = {};
		for(unsigned I = 0; I < As.u.array.length; ++I)
		{
			const auto &V = As[(int)I];
			if(V.type != json_string || V.u.string.length > 4096)
				return false;
			Json R(JsonParse((const char *)V, V.u.string.length), json_value_free);
			CAsset A;
			if(!R || !ParseAsset(*R, Number(*R, "kind"), A) || Seen[A.m_Kind] || (A.m_Kind == MAPART ? P.m_Art : P.m_Names[A.m_Kind]) != ((A.m_Kind == CURSOR || A.m_Kind == MAPART) ? A.Key() : A.LocalName()))
				return false;
			Seen[A.m_Kind] = true;
			P.m_Assets.push_back(A);
		}
		for(int Kind : {CURSOR, MAPART})
		{
			const auto &Key = Kind == MAPART ? P.m_Art : P.m_Names[CURSOR];
			if(!Seen[Kind] && Key.starts_with("local_"))
			{
				const auto Name = Field(*J, Kind == CURSOR ? "cursorFile" : "artFile");
				if(!Name.empty())
				{
					if(!SafeName(Name))
						return false;
					CAsset A;
					A.m_Kind = Kind;
					A.m_Local = true;
					A.m_Name = Name;
					const auto Path = A.Path();
					A.m_Hash = Digest(Path.data(), Path.size());
					if(A.Key() != Key)
						return false;
					if(Portable)
					{
						P.m_Assets.push_back(A);
						Seen[Kind] = true;
						continue;
					}
				}
				if(Portable)
					return false;
				auto It = Market.m_Library.find(Key);
				if(It == Market.m_Library.end() || !It->second.m_Local || It->second.m_Kind != Kind)
					return false;
				P.m_Assets.push_back(It->second);
				Seen[Kind] = true;
			}
		}
		return (P.m_Art.empty() || Seen[MAPART]) && (P.m_Names[CURSOR].empty() || Seen[CURSOR]);
	}
}
static void ContinuePreset(CGameClient *G)
{
	if(!PendingPreset || Market.Busy())
		return;
	auto &P = *PendingPreset;
	if(Market.m_PresetFailed)
	{
		PendingPreset.reset();
		return;
	}
	const char *Dirs[] = {"game", "skins", "entities", "particles", "emoticons", "cursors", "hud", "extras"};
	for(int I = 0; I < 8; ++I)
	{
		const auto &N = P.m_Names[I];
		if(N.empty() || N == "default")
			continue;
		if(I < MAPART && std::any_of(P.m_Assets.begin(), P.m_Assets.end(), [&](const CAsset &A) { return A.m_Kind == I; }))
			continue;
		std::string Base = I == SKIN ? "skins/" : std::string("assets/") + Dirs[I] + "/";
		if(I == CURSOR || (!G->Storage()->FileExists((Base + N + ".png").c_str(), IStorage::TYPE_ALL) &&
					  !G->Storage()->FileExists((Base + N + "/" + (I == ENTITIES ? "ddnet" : Dirs[I]) + ".png").c_str(), IStorage::TYPE_ALL)))
		{
			Market.m_Status = "A local preset resource is missing";
			PendingPreset.reset();
			return;
		}
	}
	for(const auto &A : P.m_Assets)
	{
		CImageInfo Img;
		if(!Decode(ReadAsset(G->Storage(), A), Img, &A))
		{
			Market.Install(G, A, true);
			return;
		}
	}
	for(const auto &A : P.m_Assets)
		if(!Market.Apply(G, A))
		{
			PendingPreset.reset();
			return;
		}

	for(int I = 0; I < 8; ++I)
	{
		const auto &N = P.m_Names[I];
		if(I < MAPART && std::any_of(P.m_Assets.begin(), P.m_Assets.end(), [&](const CAsset &A) { return A.m_Kind == I; }))
			continue;
		if(I == CURSOR)
		{
			if(N.empty() && !Market.m_Cursor.empty())
			{
				auto T = G->Graphics()->LoadTexture("gui_cursor.png", IStorage::TYPE_ALL);
				if(!T.IsNullTexture() && T.IsValid())
				{
					auto &Old = g_pData->m_aImages[IMAGE_CURSOR].m_Id;
					G->Graphics()->UnloadTexture(&Old);
					Old = T;
					Market.m_Cursor.clear();
					G->Storage()->RemoveFile("ero-market/cursor", IStorage::TYPE_SAVE);
				}
			}
			continue;
		}
		if(N.empty())
			continue;
		switch(I)
		{
		case GAME:
			if(N != g_Config.m_ClAssetGame)
			{
				G->LoadGameSkin(N.c_str());
				str_copy(g_Config.m_ClAssetGame, N.c_str());
			}
			break;
		case SKIN:
			if(N != g_Config.m_ClPlayerSkin)
			{
				str_copy(g_Config.m_ClPlayerSkin, N.c_str());
				if(G->Client()->State() == IClient::STATE_ONLINE && !G->Client()->IsSixup())
					G->SendInfo(false);
			}
			break;
		case ENTITIES:
			if(N != g_Config.m_ClAssetsEntities)
			{
				G->m_MapImages.ChangeEntitiesPath(N.c_str());
				str_copy(g_Config.m_ClAssetsEntities, N.c_str());
			}
			break;
		case PARTICLES:
			if(N != g_Config.m_ClAssetParticles)
			{
				G->LoadParticlesSkin(N.c_str());
				str_copy(g_Config.m_ClAssetParticles, N.c_str());
			}
			break;
		case EMOTES:
			if(N != g_Config.m_ClAssetEmoticons)
			{
				G->LoadEmoticonsSkin(N.c_str());
				str_copy(g_Config.m_ClAssetEmoticons, N.c_str());
			}
			break;
		case 6:
			if(N != g_Config.m_ClAssetHud)
			{
				G->LoadHudSkin(N.c_str());
				str_copy(g_Config.m_ClAssetHud, N.c_str());
			}
			break;
		case 7:
			if(N != g_Config.m_ClAssetExtras)
			{
				G->LoadExtrasSkin(N.c_str());
				str_copy(g_Config.m_ClAssetExtras, N.c_str());
			}
			break;
		}
	}
	if(P.m_Art.empty() && !Market.m_Backdrop.empty())
		ClearBackdrop(G);
	if(P.m_Visuals)
		EroExperience::ApplyVisuals(*P.m_Visuals);
	g_Config.m_TcMenuTheme = P.m_Theme;
	g_Config.m_UiColor = P.m_Color;
	if(P.m_Background != g_Config.m_ClMenuMap)
	{
		for(const auto &Theme : G->m_MenuBackground.GetThemes())
			if(Theme.m_Name == P.m_Background)
			{
				str_copy(g_Config.m_ClMenuMap, P.m_Background.c_str());
				G->m_MenuBackground.LoadMenuBackground();
				break;
			}
	}
	Market.m_Status = "Applied";
	PendingPreset.reset();
}
namespace
{
	struct CPackJob final : public IJob
	{
		IStorage *m_pStorage;
		std::string m_Path, m_Manifest;
		CPreset m_Preset;
		std::vector<std::pair<CAsset, std::string>> m_Files;
		bool m_Export, m_Valid = false;
		CPackJob(IStorage *pStorage, std::string Path, bool Export) :
			m_pStorage(pStorage), m_Path(std::move(Path)), m_Export(Export) {}

		void Run() override
		{
			std::string Data;
			std::string_view Input;
			if(m_Export)
			{
				if(m_pStorage->FileExists(m_Path.c_str(), IStorage::TYPE_SAVE))
					return;
				Data = EroPack::Magic;
				if(!EroPack::Append(Data, m_Manifest, 32768))
					return;
			}
			else
			{
				Data = Read(m_pStorage, m_Path, EroPack::MaxSize);
				Input = Data;
				if(!EroPack::Open(Input) || !EroPack::Take(Input, m_Manifest, 32768))
					return;
			}
			if(!ParsePreset(m_Manifest, m_Preset, true) || SerializePreset(m_Preset) != m_Manifest)
				return;
			for(int Kind = 0; Kind < NUM_KINDS; ++Kind)
			{
				auto It = std::find_if(m_Preset.m_Assets.begin(), m_Preset.m_Assets.end(), [Kind](const CAsset &A) { return A.m_Kind == Kind; });
				CAsset A;
				if(It != m_Preset.m_Assets.end())
					A = *It;
				else
				{
					if(Kind >= CURSOR || m_Preset.m_Names[Kind].empty() || m_Preset.m_Names[Kind] == "default")
						continue;
					A.m_Local = true;
					A.m_Kind = Kind;
					A.m_Name = m_Preset.m_Names[Kind];
				}
				std::string Bytes;
				if(m_Export)
				{
					Bytes = ReadAsset(m_pStorage, A);
					if(!EroPack::Append(Data, Bytes, MAX_FILE))
						return;
				}
				else if(!EroPack::Take(Input, Bytes, MAX_FILE))
					return;
				if(A.m_Local)
				{
					if(!PngHeader(reinterpret_cast<const uint8_t *>(Bytes.data()), Bytes.size(), Kind, A.m_Width, A.m_Height))
						return;
					A.m_Size = int(Bytes.size());
					const auto Path = A.Path();
					A.m_Hash = Digest(Path.data(), Path.size());
				}
				CImageInfo Image;
				if(!Bytes.ends_with(std::string_view("\x00\x00\x00\x00IEND\xae\x42\x60\x82", 12)) || !Decode(Bytes, Image, &A))
					return;
				if(!m_Export)
					m_Files.emplace_back(std::move(A), std::move(Bytes));
			}
			if(m_Export)
			{
				EroPack::Seal(Data);
				if(m_pStorage->FileExists(m_Path.c_str(), IStorage::TYPE_SAVE) || !Store(m_pStorage, m_Path, Data))
					return;
			}
			else if(!Input.empty())
				return;
			m_Valid = true;
		}
	};

	// Slot changes and imports share one rollback point. Never replace an asset.
	bool SaveSlot(IStorage *S, const std::string &Path, const std::string &Data, const CPackJob *pPack = nullptr)
	{
		std::vector<std::pair<std::string, const std::string *>> New;
		std::vector<std::pair<std::string, std::string>> Metadata;
		if(pPack)
		{
			for(const auto &[A, Bytes] : pPack->m_Files)
			{
				if(S->FileExists(A.Path().c_str(), IStorage::TYPE_ALL))
				{
					if(ReadAsset(S, A) != Bytes)
						return false;
				}
				else
					New.emplace_back(A.Path(), &Bytes);
				if(!A.m_Local)
				{
					const auto File = "ero-market/library/" + A.Key() + ".json";
					if(S->FileExists(File.c_str(), IStorage::TYPE_SAVE))
					{
						auto It = Market.m_Library.find(A.Key());
						if(It == Market.m_Library.end() || It->second.m_Hash != A.m_Hash)
							return false;
					}
					else
						Metadata.emplace_back(File, Serialize(A));
				}
			}
		}
		for(const auto &[File, Bytes] : Metadata)
			New.emplace_back(File, &Bytes);
		const bool Existing = S->FileExists(Path.c_str(), IStorage::TYPE_SAVE);
		if(Existing)
		{
			auto Old = Read(S, Path, 32768);
			if(Old.empty() || !Store(S, Path + ".bak", Old))
				return false;
		}
		size_t Written = 0;
		for(const auto &[File, Bytes] : New)
		{
			if(S->FileExists(File.c_str(), IStorage::TYPE_ALL) || !Store(S, File, *Bytes))
				break;
			++Written;
		}
		if(Written != New.size() || !(Data.empty() ? Existing && S->RemoveFile(Path.c_str(), IStorage::TYPE_SAVE) : Store(S, Path, Data)))
		{
			while(Written)
				S->RemoveFile(New[--Written].first.c_str(), IStorage::TYPE_SAVE);
			return false;
		}
		if(pPack)
		{
			for(const auto &[A, Bytes] : pPack->m_Files)
			{
				Market.m_Library.insert_or_assign(A.Key(), A);
				Market.m_Installed.insert(A.Key());
			}
			++Market.m_Revision;
			Market.m_Dirty = true;
		}
		return true;
	}
}
static void RemoveDownload(CGameClient *G, const CAsset &A)
{
	Market.m_Status = "Resource in use";
	if(A.m_Local || Market.Busy() || PendingPreset || Market.m_Scan || !Market.m_Installed.count(A.Key()))
		return;
	const auto Name = A.LocalName();
	const char *apActive[] = {g_Config.m_ClAssetGame, g_Config.m_ClPlayerSkin, g_Config.m_ClAssetsEntities, g_Config.m_ClAssetParticles, g_Config.m_ClAssetEmoticons};
	if(A.m_Kind < CURSOR && !str_comp_nocase(Name.c_str(), apActive[A.m_Kind]))
		return;
	if(A.m_Kind == SKIN)
	{
		if(!str_comp_nocase(Name.c_str(), g_Config.m_ClDummySkin))
			return;
		for(const auto &Client : G->m_aClients)
			if(Client.m_Active && !str_comp_nocase(Client.m_aSkinName, Name.c_str()))
				return;
	}
	const auto Path = A.Path();
	for(const auto &[Key, Asset] : Market.m_Library)
		if(Asset.Path() == Path && Market.Active(Asset))
			return;
	if(Market.Active(A))
		return;
	auto *S = G->Storage();
	auto Bytes = ReadAsset(S, A);
	if(Bytes.empty() || Digest(Bytes.data(), Bytes.size()) != A.m_Hash)
	{
		Market.m_Status = "Existing file kept";
		return;
	}
	Market.DropPreviews(G);
	if(!S->RemoveFile(Path.c_str(), IStorage::TYPE_SAVE))
	{
		Market.m_Status = "Cannot remove file";
		return;
	}
	for(const auto &[Key, Asset] : Market.m_Library)
		if(Asset.Path() == Path)
			Market.m_Installed.erase(Key);
	Market.m_Dirty = true;
	++Market.m_Revision;
	Market.m_Selected.clear();
	Market.m_Status = "Deleted";
}

void EroPresetPanel(CGameClient *G, CUIRect R)
{
	auto *S = G->Storage();
	static CButtonContainer s_Slots[3], s_Actions[12];
	static CLineInputBuffered<48> s_Name, s_File;
	static int s_Last = -1, s_Confirm = -1;
	static unsigned s_Revision = 0;
	static std::optional<CPreset> s_Saved, s_Preview;
	static std::shared_ptr<CPackJob> s_Job, s_Import;
	static std::string s_Data;
	const bool Locked = Market.Busy() || PendingPreset || Market.m_Scan || s_Job;
	CUIRect Row, B;
	R.HSplitTop(26, &Row, &R);
	Text(G, Row, "Ero Collections", 17);
	R.HSplitTop(25, &Row, &R);
	const float Third = Row.w / 3;
	for(int I = 0; I < 3; ++I)
	{
		Row.VSplitLeft(Third, &B, &Row);
		const auto Label = std::string(Localize("Collection")) + " " + std::to_string(I + 1);
		if(Button(G, s_Slots[I], B, Label.c_str(), PresetSlot == I) && !Locked && !s_Preview)
			PresetSlot = I;
	}
	const auto Path = SlotPath();
	if(s_Last != PresetSlot || s_Revision != Market.m_Revision)
	{
		CPreset P;
		s_Data = Read(S, Path, 32768);
		s_Saved.reset();
		if(ParsePreset(s_Data, P))
			s_Saved = std::move(P);
		s_Name.Set(s_Saved ? s_Saved->m_Title.c_str() : "");
		if(s_Last != PresetSlot)
			s_File.Set(("collection-" + std::to_string(PresetSlot + 1)).c_str());
		s_Last = PresetSlot;
		s_Revision = Market.m_Revision;
		s_Confirm = -1;
	}
	if(s_Job && s_Job->Done())
	{
		auto Job = std::move(s_Job);
		if(!Job->m_Valid)
			Market.m_Status = "Invalid pack, missing file or name in use";
		else if(Job->m_Export)
			Market.m_Status = "Pack exported";
		else
		{
			s_Preview = Job->m_Preset;
			s_Import = Job;
			Market.m_Status = "Review before import";
		}
	}
	auto Action = [&](int Id, const char *pText) {
		return Button(G, s_Actions[Id], B, Localize(pText)) && !Locked;
	};
	auto Save = [&](const std::string &Data, const CPackJob *pPack = nullptr) {
		const bool Ok = SaveSlot(S, Path, Data, pPack);
		Market.m_Status = Ok ? (Data.empty() ? "Deleted" : "Saved") : "Save failed or file conflict";
		if(Ok)
			s_Last = -1;
		s_Confirm = -1;
		return Ok;
	};
	if(s_Preview)
	{
		const auto &P = *s_Preview;
		R.HSplitTop(23, &Row, &R);
		Text(G, Row, (std::string(Localize("Preview")) + "  ·  " + P.m_Title).c_str(), 13);
		char aInfo[256];
		str_format(aInfo, sizeof(aInfo), Localize("Theme %d · Background %s · Profiles+ %s"), P.m_Theme, P.m_Background.c_str(), P.m_Visuals ? Localize("Yes") : Localize("No"));
		R.HSplitTop(17, &Row, &R);
		Text(G, Row, aInfo, 11);
		for(int I = 0; I < NUM_KINDS; ++I)
		{
			const auto &N = I == MAPART ? P.m_Art : P.m_Names[I];
			if(N.empty())
				continue;
			std::string Detail = N;
			if(s_Import)
				for(const auto &[A, Bytes] : s_Import->m_Files)
					if(A.m_Kind == I)
						Detail = A.m_Name + "  ·  " + std::to_string((Bytes.size() + 1023) / 1024) + " KiB";
			R.HSplitTop(15, &Row, &R);
			Text(G, Row, (std::string(Localize(CATEGORIES[I].m_pLabel)) + "   " + Detail).c_str(), 11);
		}
		R.HSplitTop(18, &Row, &R);
		Text(G, Row, ("HUD / Extras  ·  " + P.m_Names[6] + " / " + P.m_Names[7]).c_str(), 11);
		if(P.m_Visuals)
		{
			const auto &V = *P.m_Visuals;
			str_format(aInfo, sizeof(aInfo), "Profiles+  ·  %d / %d / %d / %d / %d / %d / %d / %d", V[0], V[1], V[2], V[3], V[4], V[5], V[6], V[7]);
			R.HSplitTop(15, &Row, &R);
			Text(G, Row, aInfo, 10);
		}
		R.HSplitTop(20, &Row, &R);
		Text(G, Row, Localize("Replace slot and its backup? Existing PNGs stay unchanged."), 10);
		R.HSplitTop(28, &Row, &R);
		Row.VSplitMid(&B, &Row);
		const bool Accept = Action(11, "Confirm import");
		B = Row;
		if(Action(10, "Cancel") || (Accept && Save(SerializePreset(P), s_Import.get())))
		{
			s_Preview.reset();
			s_Import.reset();
			if(!Accept)
				Market.m_Status = "Cancelled";
		}
		return;
	}
	if(s_Confirm >= 0)
	{
		R.HSplitTop(31, &Row, &R);
		Text(G, Row, Localize("Update slot and replace the previous backup?"), 12);
		R.HSplitTop(28, &Row, &R);
		Row.VSplitMid(&B, &Row);
		const bool Confirm = Action(11, s_Confirm == 2 ? "Confirm delete" : "Confirm");
		B = Row;
		if(Action(10, "Cancel"))
			s_Confirm = -1;
		else if(Confirm)
		{
			const int Op = s_Confirm;
			s_Confirm = -1;
			if(Op == 2)
				Save("");
			else
			{
				CPreset P;
				auto Data = Op == 3 ? Read(S, Path + ".bak", 32768) : Op == 1 ? s_Data : SerializePreset(Capture(s_Name.GetString()));
				if(!ParsePreset(Data, P) || (Op == 1 && !SafeName(s_Name.GetString())))
					Market.m_Status = "Empty or invalid preset";
				else
				{
					if(Op == 1)
						P.m_Title = s_Name.GetString();
					Save(SerializePreset(P));
				}
			}
		}
		return;
	}
	R.HSplitTop(25, &Row, &R);
	s_Name.SetEmptyText(Localize("Collection name"));
	G->Ui()->DoEditBox(&s_Name, &Row, 12, IGraphics::CORNER_ALL, {}, &SECONDARY);
	R.HSplitTop(21, &Row, &R);
	Text(G, Row, s_Saved ? (s_Saved->m_Names[GAME] + "  /  " + s_Saved->m_Names[SKIN]).c_str() : Localize("Empty preset slot"), 11);
	const char *apLabels[] = {"Save", "Rename", "Delete", "Restore backup", "Apply", "Open folder", "Export to clipboard", "Import from clipboard", "Export .eropack", "Preview .eropack"};
	for(int I = 0; I < 10; ++I)
	{
		if(I == 8)
		{
			R.HSplitTop(19, &Row, &R);
			Text(G, Row, Localize("File name in ero-market/packs (without .eropack)"), 10);
			R.HSplitTop(24, &Row, &R);
			G->Ui()->DoEditBox(&s_File, &Row, 12, IGraphics::CORNER_ALL, {}, &SECONDARY);
		}
		if(!(I % 2))
		{
			R.HSplitTop(26, &Row, &R);
			Row.VSplitMid(&B, &Row);
		}
		else
			B = Row;
		if(!Action(I, apLabels[I]))
			continue;
		if(!s_Saved && (I == 1 || I == 4 || I == 6 || I == 8))
			Market.m_Status = "Empty or invalid preset";
		else if(I < 4)
			s_Confirm = I;
		else if(I == 4)
		{
			Market.m_PresetFailed = false;
			PendingPreset = *s_Saved;
		}
		else if(I == 6)
		{
			G->Input()->SetClipboardText(s_Data.c_str());
			Market.m_Status = "Copied";
		}
		else if(I == 7)
		{
			CPreset P;
			if(ParsePreset(G->Input()->GetClipboardText(), P))
				s_Preview = std::move(P);
			else
				Market.m_Status = "Empty or invalid preset";
		}
		else
		{
			S->CreateFolder("ero-market/packs", IStorage::TYPE_SAVE);
			if(I == 5)
			{
				char aPath[IO_MAX_PATH_LENGTH];
				S->GetCompletePath(IStorage::TYPE_SAVE, "ero-market/packs", aPath, sizeof(aPath));
				G->Client()->ViewFile(aPath);
				continue;
			}
			const std::string Name = s_File.GetString();
			if(Name.empty() || !SafeName(Name))
			{
				Market.m_Status = "Invalid file name";
				continue;
			}
			s_Job = std::make_shared<CPackJob>(S, "ero-market/packs/" + Name + ".eropack", I == 8);
			if(I == 8)
				s_Job->m_Manifest = SerializePreset(*s_Saved);
			G->Engine()->AddJob(s_Job);
			Market.m_Status = "Checking pack";
		}
	}
}

void EroRecentServer(CGameClient *G, CUIRect Area)
{
	static bool Loaded = false;
	if(!Loaded)
	{
		LastServer = EroSession::Server[0] ? EroSession::Server : Read(G->Storage(), "ero-market/last-server", NETADDR_MAXSTRSIZE);
		LastTitle = EroSession::Server[0] ? EroSession::Title : Read(G->Storage(), "ero-market/last-title", 128);
		LastMap = EroSession::Server[0] ? EroSession::LastMap : Read(G->Storage(), "ero-market/last-map", 128);
		Loaded = true;
	}
	NETADDR Address;
	if(LastServer.empty() || net_addr_from_str(&Address, LastServer.c_str()) != 0)
		return;
	const auto Theme = EroThemes::Current();
	const auto Old = G->TextRender()->GetTextColor();
	Area.Draw(Theme.m_Panel.WithAlpha(g_Config.m_EroPanelOpacity * .01f), IGraphics::CORNER_ALL, g_Config.m_EroPanelRadius);
	Area.Margin(11, &Area);
	CUIRect Action, Title;
	Area.VSplitRight(115, &Area, &Action);
	Action.HMargin(13, &Action);
	Area.VSplitRight(6, &Area, nullptr);
	G->Ui()->ClipEnable(&Area);
	G->TextRender()->TextColor(EroThemes::Readable(Theme.m_Text, Theme.m_Panel));
	Area.HSplitTop(16, &Title, &Area);
	Text(G, Title, Localize(EroSession::Offer ? "Quick Return · connection interrupted" : "Recent server"), 11);
	Area.HSplitTop(24, &Title, &Area);
	Text(G, Title, LastTitle.empty() ? LastServer.c_str() : LastTitle.c_str(), 16);
	char aInfo[256];
	str_format(aInfo, sizeof(aInfo), "%s%s%s", LastServer.c_str(), LastMap.empty() ? "" : "  /  ", LastMap.c_str());
	Text(G, Area, LastTitle.empty() ? LastMap.c_str() : aInfo, 11);
	G->Ui()->ClipDisable();
	G->TextRender()->TextColor(Old);
	static CButtonContainer s_Rejoin;
	if(Button(G, s_Rejoin, Action, Localize(EroSession::Offer ? "Reconnect" : "Connect"), true))
	{
		EroSession::Offer = false;
		G->Client()->Connect(LastServer.c_str());
	}
}
