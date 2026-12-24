#include "ero_market.h"

#include "ero_backgrounds.h"
#include "ero_browser_style.h"
#include "ero_experience.h"
#include "ero_market_assets.h"
#include "ero_pack.h"
#include "ero_sakura.h"
#include "ero_session.h"
#include "ero_settings_memory.h"
#include "ero_studio_layout.h"
#include "ero_themes.h"

#include <base/hash.h>
#include <base/log.h>
#include <base/time.h>

#include <engine/engine.h>
#include <engine/font_icons.h>
#include <engine/gfx/image_manipulation.h>
#include <engine/http.h>
#include <engine/image.h>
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
#include <game/map/render_map.h>
#include <game/mapitems.h>

#include <algorithm>
#include <array>
#include <cstring>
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
		CLineInputBuffered<50> m_Search, m_LocalSearch;
		std::string m_Status, m_PageCache, m_Selected, m_Cursor, m_Query, m_Backdrop;
		IGraphics::CTextureHandle m_BackdropTexture;
		int m_BackdropWidth = 1, m_BackdropHeight = 1;
		std::vector<CAsset> m_Items, m_Previous;
		bool m_KeepScroll = false;
		int m_Weapon = 0;
		std::map<std::string, CAsset> m_Library;
		std::shared_ptr<IHttpRequest> m_Catalog, m_Download, m_Preview;
		CAsset m_Downloading, m_Previewing;
		std::map<std::string, IGraphics::CTextureHandle> m_Textures;
		std::vector<CAsset> m_Queue;
		std::vector<std::string> m_History;
		std::set<std::string> m_TriedLocal, m_Favorites, m_Installed;
		bool m_StageDownload = false, m_OriginalPreview = false, m_PresetFailed = false;
		std::shared_ptr<CAssetValidation> m_Validation, m_PreviewJob;
		bool m_RemotePreview = false;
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
			if(m_Preview)
				m_Preview->Abort();
			m_Preview.reset();
			m_Queue.clear();
			if(m_PreviewJob)
			{
				m_PreviewJob->Abort();
				m_PreviewJob.reset();
			}
			m_OriginalPreview = false;
			m_DetailBytes.clear();
			m_DetailHash.clear();
			for(auto &It : m_Textures)
				G->Graphics()->UnloadTexture(&It.second);
			m_Textures.clear();
			m_TriedLocal.clear();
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
			DropPreviews(G);
			m_Selected.clear();
			m_Items.clear();
			m_Total = 0;
			m_Query.clear();
			if(!Network)
				return;
			const auto Url = CTeeDataProvider::Page(m_Kind, m_Page, m_Search.GetString(), m_Popular);
			m_PageCache = "ero-market/cache/" + Digest(Url.data(), Url.size()) + ".json";
			bool Cached = ParsePage(Read(G->Storage(), m_PageCache, 1024 * 1024));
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
			return ApplyValidated(G, A, Img, false, Restoring);
		}
		bool ApplyValidated(CGameClient *G, const CAsset &A, CImageInfo &Img, bool Dummy = false, bool Restoring = false)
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
				if(Dummy)
					str_copy(g_Config.m_ClDummySkin, Name);
				else
					str_copy(g_Config.m_ClPlayerSkin, Name);
				if(G->Client()->State() == IClient::STATE_ONLINE)
				{
					if(G->Client()->IsSixup())
					{
						m_Status = "Saved for a Teeworlds 0.6 server";
						return true;
					}
					if(Dummy)
					{
						if(G->Client()->DummyConnected())
							G->SendDummyInfo(false);
					}
					else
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
		void DecodePreview(CGameClient *G, std::string B, bool Remote)
		{
			m_RemotePreview = Remote;
			m_PreviewJob = std::make_shared<CAssetValidation>(m_Previewing, std::move(B), !m_OriginalPreview);
			G->Engine()->AddJob(m_PreviewJob);
		}
		bool Texture(CGameClient *G, const CAsset &A, CImageInfo &Img)
		{
			auto T = G->Graphics()->LoadTextureRawMove(Img, 0, A.m_Name.c_str());
			if(!T.IsValid() || T.IsNullTexture())
				return false;
			auto It = m_Textures.find(A.Key());
			if(It != m_Textures.end())
				G->Graphics()->UnloadTexture(&It->second);
			m_Textures[A.Key()] = T;
			return true;
		}
		void OpenDetail(CGameClient *G, const CAsset &A)
		{
			m_Selected = A.Key();
			m_DetailBytes.clear();
			m_DetailHash.clear();
			auto B = ReadAsset(G->Storage(), A);
			if(B.empty() && !A.m_Local)
				B = Read(G->Storage(), "ero-market/cache/orig-" + A.m_Hash + ".png", MAX_FILE);
			if(m_Preview)
			{
				m_Preview->Abort();
				m_Preview.reset();
			}
			if(m_PreviewJob)
			{
				m_PreviewJob->Abort();
				m_PreviewJob.reset();
			}
			if(!m_OriginalPreview)
				m_TriedLocal.erase(m_Previewing.Key());
			m_OriginalPreview = true;
			m_Previewing = A;
			if(!B.empty())
			{
				DecodePreview(G, std::move(B), false);
				return;
			}
			if(m_View != 0 || A.m_Local)
			{
				m_OriginalPreview = false;
				return;
			}
			m_Preview = CTeeDataProvider::Fetch(m_Http, "https://teedata.net/databasev2" + A.m_File, MAX_FILE);
		}
		void StartValidation(CGameClient *G, std::string Bytes)
		{
			m_Validation = std::make_shared<CAssetValidation>(m_Downloading, std::move(Bytes));
			G->Engine()->AddJob(m_Validation);
			m_Status = "Verifying PNG";
		}
		void RecordResult(CGameClient *G)
		{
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
				if(ParsePage(B))
				{
					Cache(G, m_PageCache, B);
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
			if(m_Preview && m_Preview->Done())
			{
				auto B = Result(m_Preview);
				m_Preview.reset();
				if(!B.empty())
					DecodePreview(G, std::move(B), true);
				else
					m_OriginalPreview = false;
			}
			if(m_PreviewJob && m_PreviewJob->Done())
			{
				auto Job = std::move(m_PreviewJob);
				if(Job->State() == IJob::STATE_DONE && Job->m_Valid && (!m_OriginalPreview || m_Selected == m_Previewing.Key()) && Texture(G, m_Previewing, Job->m_Image))
				{
					if(m_RemotePreview)
						Cache(G, "ero-market/cache/orig-" + m_Previewing.m_Hash + ".png", Job->m_Bytes);
					if(m_OriginalPreview)
					{
						m_DetailHash = m_Previewing.m_Hash;
						m_DetailBytes = std::move(Job->m_Bytes);
					}
				}
				else if(!m_RemotePreview && !m_Previewing.m_Local && m_View == 0 && !Job->m_Valid)
				{
					m_Preview = CTeeDataProvider::Fetch(m_Http, "https://teedata.net/databasev2" + m_Previewing.m_File, MAX_FILE);
					return;
				}
				m_OriginalPreview = false;
			}
			if(m_Rendered && !m_Preview && !m_PreviewJob && !m_Queue.empty())
			{
				m_Previewing = m_Queue.back();
				m_Queue.pop_back();
				if(m_Textures.count(m_Previewing.Key()))
					return;
				auto B = ReadAsset(G->Storage(), m_Previewing);
				if(B.empty() && !m_Previewing.m_Local)
					B = Read(G->Storage(), "ero-market/cache/orig-" + m_Previewing.m_Hash + ".png", MAX_FILE);
				if(!B.empty())
				{
					DecodePreview(G, std::move(B), false);
					return;
				}
				if(m_View == 0 && !m_Previewing.m_Local)
					m_Preview = CTeeDataProvider::Fetch(m_Http, "https://teedata.net/databasev2" + m_Previewing.m_File, MAX_FILE);
			}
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
		if(It == Market.m_Textures.end())
			return;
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
		Gr->SetColor(1, 1, 1, 1);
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
	void ToggleFavorite(CGameClient *G, const CAsset &A);

	void DrawStudioBackdrop(CGameClient *G, CUIRect R, bool Decor, bool Animate)
	{
		if(!Decor)
		{
			R.Draw(ColorRGBA(.23f, .23f, .26f, 1), IGraphics::CORNER_ALL, 8);
			return;
		}
		R.Draw4(ColorRGBA(.09f, .08f, .19f, 1), ColorRGBA(.11f, .09f, .22f, 1), ColorRGBA(.37f, .24f, .46f, 1), ColorRGBA(.31f, .22f, .43f, 1), IGraphics::CORNER_ALL, 8);
		G->Ui()->ClipEnable(&R);
		auto *Gr = G->Graphics();
		auto Circle = [&](vec2 P, float Radius, ColorRGBA Color) {Gr->TextureClear();Gr->QuadsBegin();Gr->SetColor(Color);Gr->DrawCircle(P.x,P.y,Radius,32);Gr->QuadsEnd(); };
		const vec2 Moon(R.x + R.w * .79f, R.y + R.h * .24f);
		for(int I = 4; I > 0; --I)
			Circle(Moon, R.h * (.111f + I * .028f), VIOLET.WithAlpha(.055f));
		Circle(Moon, R.h * .108f, ColorRGBA(.85f, .80f, .99f, 1));
		auto Ridge = [&](float Height, float Amplitude, ColorRGBA Color, int Seed) {
			Gr->TextureClear();
			Gr->QuadsBegin();
			Gr->SetColor(Color);
			float Prev = Height;
			for(int I = 0; I < 16; ++I)
			{
				const float Next = Height + Amplitude * std::sin((I + 1) * 1.71f + Seed) * std::sin((I + 1) * .52f + Seed);
				const float X = R.x + I * R.w / 16, X2 = X + R.w / 16;
				IGraphics::CFreeformItem Item(X, R.y + R.h * Prev, X2, R.y + R.h * Next, X, R.y + R.h * .96f, X2, R.y + R.h * .96f);
				Gr->QuadsDrawFreeform(&Item, 1);
				Prev = Next;
			}
			Gr->QuadsEnd();
		};
		Ridge(.59f, .14f, ColorRGBA(.20f, .17f, .34f, 1), 2);
		Ridge(.72f, .16f, ColorRGBA(.15f, .12f, .25f, 1), 3);
		const float Time = Animate ? std::chrono::duration<float>(time_get_nanoseconds() % std::chrono::seconds(40)).count() / 40.f : 0.f;
		for(int I = 0; I < 22; ++I)
		{
			const float Y = std::fmod(I * .619f + Time, 1.f);
			const float X = std::fmod(I * .371f + Y * .23f, 1.f);
			const float Radius = I % 3 == 0 ? 1.9f : 1.f;
			CUIRect{R.x + X * R.w, R.y + Y * R.h, Radius * 1.6f, Radius}.Draw(PINK.WithAlpha(.35f + .19f * (I % 3)), IGraphics::CORNER_ALL, 1);
		}
		for(int I = 0; I < 16; ++I)
		{
			const float W = R.w / 16;
			CUIRect{R.x + I * W, R.y + R.h * .88f, W - 1, R.h * .10f}.Draw4(ColorRGBA(.60f, .39f, .69f, 1), ColorRGBA(.61f, .38f, .70f, 1), ColorRGBA(.25f, .18f, .39f, 1), ColorRGBA(.24f, .16f, .36f, 1), IGraphics::CORNER_ALL, 3);
		}
		for(int I = 0; I < 6; ++I)
			Sakura::Blossom(vec2(R.x + R.w * (.035f + I * .052f), R.y + R.h * (.21f - .014f * I + (I % 2) * .048f)), 4.f + (I % 3));
		G->Ui()->ClipDisable();
	}

	enum class ELabAtlas
	{
		UNVERIFIED,
		ENTITIES,
		STONE,
	};

	ELabAtlas LabAtlas(const CAsset &Asset)
	{
		if(Asset.m_Kind == ENTITIES)
			return ELabAtlas::ENTITIES;
		// Exact match to the bundled atlas and generic_unhookable.rules.
		if(Asset.m_Kind == MAPART && Asset.m_Width == 1024 && Asset.m_Height == 1024 && Asset.m_Hash == "ca2e057c7745cb3f4fe1b8e932c2c822")
			return ELabAtlas::STONE;
		return ELabAtlas::UNVERIFIED;
	}

	class CStudioLab
	{
	public:
		bool m_Open = false, m_Atlas = false, m_Background = false, m_ShowTee = true;
		bool m_Light = false;
		std::array<bool, 3> m_aLayers{true, true, true};
		int m_Section = 0, m_Brightness = 2, m_Saturation = 2;
		float m_Zoom = 1.0f;
		vec2 m_Pan{}, m_LastMouse{};
		bool m_Dragging = false;
		IGraphics::CTextureHandle m_TileAtlas;
		std::array<IGraphics::CTextureHandle, 3> m_aParallax;

		void Release(IGraphics *pGraphics)
		{
			if(m_TileAtlas.IsValid())
				pGraphics->UnloadTexture(&m_TileAtlas);
			for(auto &Layer : m_aParallax)
				if(Layer.IsValid())
					pGraphics->UnloadTexture(&Layer);
		}

		void SetTiles(IGraphics *pGraphics, const CImageInfo &Image, ELabAtlas Format)
		{
			if(m_TileAtlas.IsValid())
				pGraphics->UnloadTexture(&m_TileAtlas);
			if(Format != ELabAtlas::UNVERIFIED)
				m_TileAtlas = pGraphics->LoadTextureRaw(Image, pGraphics->TextureLoadFlags(), "Ero Studio tile atlas");
		}

		void Camera(CGameClient *G, const CUIRect &Area)
		{
			const bool Hover = G->Ui()->MouseHovered(&Area);
			const vec2 Mouse = G->Ui()->MousePos();
			const bool Drag = G->Ui()->MouseButton(2) && (Hover || m_Dragging);
			if(Drag && m_Dragging)
				m_Pan += Mouse - m_LastMouse;
			m_Dragging = Drag;
			m_LastMouse = Mouse;
			const int Wheel = int(G->Input()->KeyPress(KEY_MOUSE_WHEEL_UP)) - int(G->Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN));
			if(Hover && Wheel)
			{
				const float Next = std::clamp(m_Zoom * (Wheel > 0 ? 1.2f : 1.f / 1.2f), .55f, 6.f);
				const float Ratio = Next / m_Zoom;
				m_Pan = m_Pan * Ratio + (Mouse - Area.Center()) * (1 - Ratio);
				m_Zoom = Next;
			}
			m_Pan.x = std::clamp(m_Pan.x, -Area.w * m_Zoom, Area.w * m_Zoom);
			m_Pan.y = std::clamp(m_Pan.y, -Area.h * m_Zoom, Area.h * m_Zoom);
		}

		void Toolbar(CGameClient *G, CUIRect Bar, const CAsset *pAsset)
		{
			static CButtonContainer s_Map, s_Atlas, s_Section, s_Reset, s_Tee, s_Background;
			const char *apSections[] = {"Open floor", "Stone terraces", "Corners", "Narrow corridor", "Decorated sector"};
			CUIRect B;
			const float W = Bar.w / 6;
			Bar.VSplitLeft(W, &B, &Bar);
			if(Button(G, s_Map, B, Localize("On map"), !m_Atlas && !m_Background))
			{
				m_Atlas = false;
				m_Background = false;
			}
			Bar.VSplitLeft(W, &B, &Bar);
			if(Button(G, s_Atlas, B, Localize("Atlas"), m_Atlas) && pAsset)
			{
				m_Atlas = true;
				m_Background = false;
			}
			Bar.VSplitLeft(W, &B, &Bar);
			if(Button(G, s_Background, B, Localize("Backgrounds"), m_Background))
			{
				m_Background = !m_Background;
				m_Atlas = false;
			}
			Bar.VSplitLeft(W, &B, &Bar);
			if(Button(G, s_Section, B, Localize(apSections[m_Section])))
				m_Section = (m_Section + 1) % 5;
			Bar.VSplitLeft(W, &B, &Bar);
			if(Button(G, s_Reset, B, Localize("Reset camera")))
			{
				m_Pan = {};
				m_Zoom = 1.f;
			}
			if(Button(G, s_Tee, Bar, "Tee", m_ShowTee))
				m_ShowTee = !m_ShowTee;
		}

		void DrawAtlas(CGameClient *G, CUIRect Area, IGraphics::CTextureHandle Texture, int Width, int Height)
		{
			Area.Draw(ColorRGBA(.15f, .14f, .18f, 1), IGraphics::CORNER_ALL, 6);
			if(!Texture.IsValid() || Texture.IsNullTexture() || Width <= 0 || Height <= 0)
			{
				Text(G, Area, Localize("Select an atlas from the library"), 12, TEXTALIGN_MC);
				return;
			}
			CUIRect Note;
			Area.HSplitBottom(22, &Area, &Note);
			char aInfo[80];
			str_format(aInfo, sizeof(aInfo), "%d × %d   ·   %.2f×", Width, Height, m_Zoom);
			Text(G, Note, aInfo, 11, TEXTALIGN_MC);
			const float Scale = std::min(Area.w / Width, Area.h / Height) * m_Zoom;
			G->Ui()->ClipEnable(&Area);
			auto *Gr = G->Graphics();
			Gr->TextureSet(Texture);
			Gr->QuadsBegin();
			Gr->SetColor(1, 1, 1, 1);
			const vec2 Center = Area.Center() + m_Pan;
			IGraphics::CQuadItem Quad(Center.x, Center.y, Width * Scale, Height * Scale);
			Gr->QuadsDraw(&Quad, 1);
			Gr->QuadsEnd();
			G->Ui()->ClipDisable();
		}

		ColorRGBA BackdropTint() const
		{
			const float Value = .58f + .105f * m_Brightness;
			const float Saturation = m_Saturation * .23f;
			return ColorRGBA(Value * (1.f - .13f * Saturation), Value * (1.f - .30f * Saturation), std::min(1.f, Value * (1.f + .18f * Saturation)), 1);
		}

		void DrawBackground(CGameClient *G, CUIRect Area, IGraphics::CTextureHandle Selected, int Width, int Height)
		{
			const char *apPaths[] = {"mapres/winter_mountains3.png", "mapres/winter_mountains2.png", "mapres/winter_mountains.png"};
			auto *Gr = G->Graphics();
			Area.Draw(m_Light ? ColorRGBA(.66f, .66f, .71f, 1) : ColorRGBA(.10f, .09f, .18f, 1), IGraphics::CORNER_ALL, 5);
			G->Ui()->ClipEnable(&Area);
			for(int Layer = 0; Layer < 3; ++Layer)
			{
				if(!m_aLayers[Layer])
					continue;
				const bool UsesSelection = Layer == 0 && Selected.IsValid() && Width > 0 && Height > 0;
				auto &Default = m_aParallax[Layer];
				if(!UsesSelection && !Default.IsValid())
					Default = Gr->LoadTexture(apPaths[Layer], IStorage::TYPE_ALL);
				Gr->TextureSet(UsesSelection ? Selected : Default);
				Gr->QuadsBegin();
				Gr->SetColor(BackdropTint());
				const float Speed = .18f + .36f * Layer;
				const float Aspect = UsesSelection ? float(Width) / Height : 2.f;
				const float W = std::max(Area.w, Area.h * Aspect) * m_Zoom;
				const float H = W / Aspect;
				const vec2 Offset = m_Pan * Speed;
				IGraphics::CQuadItem Quad(Area.Center().x + Offset.x, Layer == 0 ? Area.Center().y + Offset.y : Area.y + Area.h * (.70f + .10f * Layer) + Offset.y, W, H);
				Gr->QuadsDraw(&Quad, 1);
				Gr->QuadsEnd();
			}
			G->Ui()->ClipDisable();
		}

		void DrawMap(CGameClient *G, const CScreenRect &Scene, vec2 Size, float Floor, IGraphics::CTextureHandle Texture, ELabAtlas Format)
		{
			constexpr int Width = 25, Height = 12;
			constexpr int FloorRow = 9;
			constexpr float Tile = 32.f;
			std::array<CTile, Width * Height> aTiles{};
			auto Block = [&](int Left, int Top, int Right, int Bottom, int Index) {
				for(int Y = Top; Y <= Bottom; ++Y)
					for(int X = Left; X <= Right; ++X)
						aTiles[Y * Width + X].m_Index = Index;
			};
			Block(0, FloorRow, Width - 1, Height - 1, TILE_SOLID);
			switch(m_Section)
			{
			case 0:
				Block(7, 6, 11, 6, TILE_SOLID);
				Block(15, 8, 18, 8, TILE_NOHOOK);
				break;
			case 1:
				Block(2, 7, 6, 8, TILE_NOHOOK);
				Block(7, 6, 10, 8, TILE_NOHOOK);
				Block(14, 7, 18, 8, TILE_SOLID);
				break;
			case 2:
				Block(7, 4, 7, 8, TILE_SOLID);
				Block(8, 5, 10, 5, TILE_SOLID);
				Block(15, 5, 17, 5, TILE_NOHOOK);
				Block(17, 6, 17, 8, TILE_NOHOOK);
				break;
			case 3:
				Block(4, 4, 20, 5, TILE_NOHOOK);
				Block(4, 6, 4, 7, TILE_SOLID);
				Block(14, 8, 19, 8, TILE_FREEZE);
				break;
			case 4:
				Block(4, 8, 7, 8, TILE_FREEZE);
				Block(8, 8, 9, 8, TILE_UNFREEZE);
				Block(15, 8, 17, 8, TILE_DEATH);
				Block(18, 8, 18, 8, TILE_FINISH);
				Block(7, 4, 11, 4, TILE_SOLID);
				Block(13, 5, 17, 5, TILE_NOHOOK);
				break;
			}
			if(Format == ELabAtlas::STONE)
			{
				for(int Y = 0; Y < Height; ++Y)
					for(int X = 0; X < Width; ++X)
					{
						auto &T = aTiles[Y * Width + X];
						if(!T.m_Index)
							continue;
						// Use intact square variants from the three material blocks in the original atlas.
						const int Offset = T.m_Index == TILE_NOHOOK ? 7 : T.m_Index == TILE_SOLID ? 0 :
															    128;
						const int aVariants[] = {16, 17, 18, 32, 33, 34};
						T.m_Index = aVariants[(X + 3 * Y) % 6] + Offset;
					}
			}
			auto *Gr = G->Graphics();
			const vec2 Origin(Size.x * .50f - Width * Tile * .50f, Floor - FloorRow * Tile);
			Gr->MapScreen(Scene.Move(-Origin));
			Gr->TextureSet(Texture);
			G->RenderMap()->RenderTilemap(aTiles.data(), Width, Height, Tile, ColorRGBA(1, 1, 1, 1), LAYERRENDERFLAG_TRANSPARENT);
			Gr->MapScreen(Scene);
		}
	};

	struct CAdjustment
	{
		vec2 m_A{0, 0}, m_B{1, 1};
		int m_Light = 0, m_Sat = 0, m_Contrast = 0, m_Tint = 0;
		ColorRGBA m_Start{0xac8bffu}, m_End{0x66d5ddu};
		void Apply(CImageInfo &Image) const
		{
			int W = Image.m_Width, H = Image.m_Height;
			int X0 = std::min(W - 1, int(std::min(m_A.x, m_B.x) * W)), Y0 = std::min(H - 1, int(std::min(m_A.y, m_B.y) * H));
			int X1 = std::min(W, 1 + int(std::max(m_A.x, m_B.x) * W)), Y1 = std::min(H, 1 + int(std::max(m_A.y, m_B.y) * H));
			for(int y = Y0; y < Y1; ++y)
				for(int x = X0; x < X1; ++x)
				{
					auto C = Image.PixelColor(x, y);
					if(C.a == 0)
						continue;
					auto Target = EroThemes::Blend(m_Start, m_End, float(x - X0) / std::max(1, X1 - X0 - 1));
					float L = .213f * C.r + .715f * C.g + .072f * C.b;
					for(int i = 0; i < 3; i++)
					{
						float V = C[i] + (C[i] - L) * m_Sat * .01f;
						V += (Target[i] - V) * m_Tint * .01f;
						C[i] = std::clamp(.5f + (V - .5f) * (1 + m_Contrast * .01f) + m_Light * .01f, 0.f, 1.f);
					}
					Image.SetPixelColor(x, y, C);
				}
		}
	};
	struct CCanvasJob final : public IJob
	{
		CAsset m_Source;
		std::shared_ptr<CImageInfo> m_Input, m_Result;
		CAdjustment m_Adjust;
		IStorage *m_pStorage = nullptr;
		std::string m_Path;
		bool m_Ok = false;
		void Run() override
		{
			if(!m_pStorage)
			{
				m_Result = std::make_shared<CImageInfo>(m_Input->DeepCopy());
				m_Adjust.Apply(*m_Result);
				m_Ok = true;
				return;
			}
			CByteBufferWriter Writer;
			if(!CImageLoader::SavePng(Writer, *m_Input) || Writer.Size() > MAX_FILE)
				return;
			std::string Data(reinterpret_cast<const char *>(Writer.Data()), Writer.Size());
			std::string Base = std::string(CATEGORIES[m_Source.m_Kind].m_pDir) + "/studio_" + std::to_string(uint64_t(time_get()) % 1000000000000000ULL);
			m_Path = Base + ".png";
			if(m_pStorage->FileExists(m_Path.c_str(), IStorage::TYPE_ALL) || m_pStorage->FileExists((Base + ".source.txt").c_str(), IStorage::TYPE_ALL))
				return;
			std::string Credit = m_Source.m_Name + "\n" + m_Source.m_Author + "\n" + m_Source.m_File + "\n" + m_Source.m_Hash + "\n";
			if(!Store(m_pStorage, Base + ".source.txt", Credit))
				return;
			m_Ok = Store(m_pStorage, m_Path, Data);
			if(!m_Ok)
				m_pStorage->RemoveFile((Base + ".source.txt").c_str(), IStorage::TYPE_SAVE);
		}
	};
	struct CWorkshop
	{
		int m_Tab = 0, m_Index = 0, m_Zoom = 100, m_Stop = 0, m_Drag = -1, m_Slot = 0;
		bool m_Pick = false, m_Select = false, m_Snap = true, m_Loaded = false, m_Sounds = false;
		std::deque<std::shared_ptr<CImageInfo>> m_Images;
		std::shared_ptr<CCanvasJob> m_Task;
		IGraphics::CTextureHandle m_Texture;
		CAsset m_Source;
		CAdjustment m_Edit;
		std::deque<ColorRGBA> m_History;
		EroLayout::TLayout m_Layout;
		std::string m_Status;
		void Release(CGameClient *G)
		{
			if(m_Texture.IsValid())
				G->Graphics()->UnloadTexture(&m_Texture);
			m_Images.clear();
			m_Index = 0;
			m_Task.reset();
			m_Status.clear();
			m_Select = false;
		}
		void Source(CGameClient *G, const CAsset &A, CImageInfo &Image)
		{
			Release(G);
			m_Source = A;
			m_Images.push_back(std::make_shared<CImageInfo>(Image.DeepCopy()));
			m_Edit.m_A = {0, 0};
			m_Edit.m_B = {1, 1};
			m_Zoom = 100;
		}
		void Tick(CGameClient *G)
		{
			if(!m_Task || !m_Task->Done())
				return;
			auto T = std::move(m_Task);
			if(T->State() != IJob::STATE_DONE || !T->m_Ok)
			{
				m_Status = Localize("Operation failed");
				return;
			}
			if(T->m_pStorage)
			{
				m_Status = T->m_Path;
				Market.Scan(G);
				return;
			}
			m_Images.resize(m_Index + 1);
			m_Images.push_back(T->m_Result);
			while(m_Images.size() > std::clamp<size_t>(33554432 / (T->m_Result->m_Width * T->m_Result->m_Height * 4), 2, 16))
				m_Images.pop_front();
			m_Index = int(m_Images.size()) - 1;
			if(m_Texture.IsValid())
				G->Graphics()->UnloadTexture(&m_Texture);
			m_Status.clear();
		}
		void Render(CGameClient *G, CUIRect Area)
		{
			auto *Ui = G->Ui();
			auto *Gr = G->Graphics();
			auto P = EroBrowserStyle::Palette();
			static CButtonContainer s_Ids[6][64];
			auto &Ids = s_Ids[m_Tab];
			auto Row = [](CUIRect &R, float H = 26.f) {CUIRect B;R.HSplitTop(H,&B,&R);return B; };
			auto Btn = [&](int Id, CUIRect &R, const char *Label, bool Active = false) { return Button(G, Ids[Id], Row(R), Localize(Label), Active); };
			auto Slider = [&](int Id, CUIRect &R, const char *Label, int &V, int Min, int Max) {
				char T[96];
				str_format(T, sizeof(T), "%s   %d", Localize(Label), V);
				Text(G, Row(R, 17), T, 11);
				auto Rail = Row(R, 17);
				V = Min + round_to_int((Max - Min) * Ui->DoScrollbarH(&Ids[Id], &Rail, float(V - Min) / (Max - Min)));
			};
			auto Panel = [&](CUIRect &R) {R.Draw(EroThemes::Blend(P.m_Panel,P.m_Text,.16f),IGraphics::CORNER_ALL,7);R.Margin(1,&R);R.Draw(P.m_Panel,IGraphics::CORNER_ALL,6);R.Margin(8,&R); };
			auto Mouse = Ui->MousePos();
			auto &Color = m_Stop ? m_Edit.m_End : m_Edit.m_Start;
			auto Remember = [&]() {if(m_History.empty()||m_History.front()!=Color)m_History.push_front(Color);if(m_History.size()>8)m_History.pop_back(); };
			if(m_Tab == 4)
			{
				Text(G, Row(Area, 18), Localize(Market.m_Status.c_str()), 10);
				EroPresetPanel(G, Area);
				return;
			}
			if(m_Tab == 0)
			{
				Panel(Area);
				Text(G, Row(Area, 32), Localize("Installed sounds"), 17);
				const int Sounds[] = {SOUND_GUN_FIRE, SOUND_SHOTGUN_FIRE, SOUND_GRENADE_FIRE, SOUND_HAMMER_FIRE, SOUND_LASER_FIRE, SOUND_HOOK_ATTACH_GROUND, SOUND_PLAYER_JUMP, SOUND_PLAYER_AIRJUMP, SOUND_PICKUP_HEALTH, SOUND_PICKUP_ARMOR, SOUND_CHAT_CLIENT, SOUND_CHAT_HIGHLIGHT};
				const char *Names[] = {"Gun", "Shotgun", "Grenade", "Hammer", "Laser", "Hook", "Jump", "Air jump", "Health", "Armor", "Chat", "Highlight"};
				for(int i = 0; i < 12; i += 2)
				{
					CUIRect A, B;
					Row(Area, 38).VSplitMid(&A, &B, 6);
					for(int j = i; j < i + 2; j++)
						if(Button(G, Ids[j], j == i ? A : B, Localize(Names[j]), false, FontIcon::PLAY))
							G->m_Sounds.Play(CSounds::CHN_GUI, Sounds[j], .5f);
				}
				if(Btn(15, Area, "Back to resources"))
					m_Sounds = false;
				return;
			}
			CUIRect Tools, Center, Side;
			float Width = std::clamp(Area.w * .20f, 102.f, 184.f);
			Area.VSplitLeft(Width, &Tools, &Center);
			Center.VSplitLeft(6, nullptr, &Center);
			Center.VSplitRight(Width + 10, &Center, &Side);
			Center.VSplitRight(6, &Center, nullptr);
			Panel(Tools);
			Panel(Center);
			Panel(Side);
			if(m_Tab == 1)
			{
				if(m_Images.empty())
				{
					Text(G, Center, Localize("Select a PNG in Resources"), 12, TEXTALIGN_MC);
					if(Btn(1, Tools, "Resources"))
						m_Tab = 0;
					return;
				}
				Text(G, Row(Tools), Localize("Selection"), 14);
				if(Btn(0, Tools, "Rectangle", !m_Pick))
					m_Pick = false;
				if(Btn(1, Tools, "Eyedropper", m_Pick))
					m_Pick = true;
				if(Btn(2, Tools, "Select all"))
				{
					m_Edit.m_A = {0, 0};
					m_Edit.m_B = {1, 1};
				}
				Slider(3, Tools, "Zoom", m_Zoom, 25, 300);
				if(!m_Task)
				{
					int Before = m_Index;
					if(Btn(4, Tools, "Undo") && m_Index > 0)
						--m_Index;
					if(Btn(5, Tools, "Redo") && m_Index + 1 < int(m_Images.size()))
						++m_Index;
					if(m_Index != Before && m_Texture.IsValid())
						Gr->UnloadTexture(&m_Texture);
				}
				auto &Image = m_Images[m_Index];
				Text(G, Row(Center), m_Source.m_Name.c_str(), 14);
				Text(G, Row(Center, 18), m_Source.m_Author.c_str(), 11);
				CUIRect Footer;
				Center.HSplitBottom(24, &Center, &Footer);
				Text(G, Footer, m_Task ? Localize("Processing") : m_Status.c_str(), 10);
				if(!m_Texture.IsValid())
					m_Texture = Gr->LoadTextureRaw(*Image, 0, "Studio canvas");
				float Scale = std::min(Center.w / Image->m_Width, Center.h / Image->m_Height) * m_Zoom * .01f;
				float W = Scale * Image->m_Width, H = Scale * Image->m_Height;
				if(Ui->MouseHovered(&Center) && Ui->MouseButton(1))
					m_Pan += Mouse - m_Last;
				m_Last = Mouse;
				m_Pan.x = std::clamp(m_Pan.x, -std::max(0.f, (W - Center.w) / 2), std::max(0.f, (W - Center.w) / 2));
				m_Pan.y = std::clamp(m_Pan.y, -std::max(0.f, (H - Center.h) / 2), std::max(0.f, (H - Center.h) / 2));
				CUIRect Canvas{Center.Center().x - W / 2 + m_Pan.x, Center.Center().y - H / 2 + m_Pan.y, W, H};
				Ui->ClipEnable(&Center);
				Gr->TextureSet(m_Texture);
				Gr->QuadsBegin();
				Gr->SetColor(1, 1, 1, 1);
				IGraphics::CQuadItem Quad(Canvas.x, Canvas.y, W, H);
				Gr->QuadsDrawTL(&Quad, 1);
				Gr->QuadsEnd();
				Gr->TextureClear();
				vec2 UV{std::clamp((Mouse.x - Canvas.x) / W, 0.f, 1.f), std::clamp((Mouse.y - Canvas.y) / H, 0.f, 1.f)};
				if(Ui->MouseHovered(&Center) && Ui->MouseHovered(&Canvas) && Ui->MouseButtonClicked(0))
				{
					if(m_Pick)
					{
						Color = Image->PixelColor(std::min(Image->m_Width - 1, size_t(UV.x * Image->m_Width)), std::min(Image->m_Height - 1, size_t(UV.y * Image->m_Height))).WithAlpha(1);
						Remember();
					}
					else
					{
						m_Select = true;
						m_Edit.m_A = UV;
					}
				}
				if(!Ui->MouseButton(0))
					m_Select = false;
				if(m_Select)
					m_Edit.m_B = UV;
				auto A = m_Edit.m_A, B = m_Edit.m_B;
				CUIRect Sel{Canvas.x + std::min(A.x, B.x) * W, Canvas.y + std::min(A.y, B.y) * H, std::abs(A.x - B.x) * W, std::abs(A.y - B.y) * H};
				for(float k : {0.f, 1.f})
				{
					CUIRect{Sel.x, Sel.y + k * Sel.h, Sel.w, 1}.Draw(P.m_Accent, 0, 0);
					CUIRect{Sel.x + k * Sel.w, Sel.y, 1, Sel.h}.Draw(P.m_Accent, 0, 0);
				}
				Ui->ClipDisable();
				Text(G, Row(Side), Localize("Adjustment"), 14);
				Row(Side, 22).Draw4(m_Edit.m_Start, m_Edit.m_End, m_Edit.m_Start, m_Edit.m_End, IGraphics::CORNER_ALL, 3);
				if(Btn(6, Side, "Colors"))
					m_Tab = 2;
				Slider(7, Side, "Tint", m_Edit.m_Tint, 0, 100);
				Slider(8, Side, "Brightness", m_Edit.m_Light, -100, 100);
				Slider(9, Side, "Saturation", m_Edit.m_Sat, -100, 100);
				Slider(10, Side, "Contrast", m_Edit.m_Contrast, -100, 100);
				if(!m_Task)
				{
					bool Apply = Btn(11, Side, "Apply", true), Save = Btn(12, Side, "Save new PNG");
					if(Apply || Save)
					{
						m_Task = std::make_shared<CCanvasJob>();
						m_Task->m_Source = m_Source;
						m_Task->m_Input = Image;
						m_Task->m_Adjust = m_Edit;
						if(Save)
							m_Task->m_pStorage = G->Storage();
						else
						{
							m_Edit.m_Tint = m_Edit.m_Sat = m_Edit.m_Contrast = m_Edit.m_Light = 0;
						}
						G->Engine()->AddJob(m_Task);
					}
				}
				return;
			}
			if(m_Tab == 2)
			{
				Text(G, Row(Tools), Localize("Gradient"), 14);
				if(Btn(0, Tools, "Start color", !m_Stop))
				{
					m_Stop = 0;
					return;
				}
				if(Btn(1, Tools, "End color", m_Stop))
				{
					m_Stop = 1;
					return;
				}
				if(Btn(2, Tools, "Solid color"))
					m_Edit.m_Start = m_Edit.m_End = Color;
				if(Btn(3, Tools, "Eyedropper"))
				{
					m_Pick = true;
					m_Tab = 1;
				}
				if(Btn(4, Tools, "Save swatch"))
					Remember();
				Text(G, Row(Tools), Localize("History"), 12);
				for(unsigned i = 0; i < m_History.size(); i++)
				{
					auto R = Row(Tools, 21);
					R.Margin(2, &R);
					R.Draw(m_History[i], IGraphics::CORNER_ALL, 3);
					if(Ui->DoButtonLogic(&Ids[20 + i], 0, &R, BUTTONFLAG_LEFT))
						Color = m_History[i];
				}
				CUIRect Ramp;
				Center.HSplitBottom(38, &Center, &Ramp);
				Ramp.Draw4(m_Edit.m_Start, m_Edit.m_End, m_Edit.m_Start, m_Edit.m_End, IGraphics::CORNER_ALL, 5);
				if(Ui->MouseHovered(&Ramp) && Ui->MouseButtonClicked(0))
					Color = EroThemes::Blend(m_Edit.m_Start, m_Edit.m_End, (Mouse.x - Ramp.x) / Ramp.w);
				float Radius = .46f * std::min(Center.w, Center.h);
				vec2 Delta = (Mouse - Center.Center()) / Radius;
				auto HSV = color_cast<ColorHSVA>(Color);
				constexpr float Tau = 6.2831853f;
				auto Hue = [](vec2 V) { return (std::atan2(V.y, V.x) + 3.14159265f) / 6.2831853f; };
				if(!m_Wheel.IsValid())
				{
					CImageInfo Img;
					Img.m_Width = Img.m_Height = 192;
					Img.m_Format = CImageInfo::FORMAT_RGBA;
					Img.AllocateFillZero();
					for(int y = 0; y < 192; y++)
						for(int x = 0; x < 192; x++)
						{
							vec2 V = vec2(x - 95.5f, y - 95.5f) / 96.f;
							if(length(V) <= 1)
								Img.SetPixelColor(x, y, color_cast<ColorRGBA>(ColorHSVA(Hue(V), length(V), 1)));
						}
					m_Wheel = Gr->LoadTextureRawMove(Img, 0, "Studio HSV");
				}
				if(length(Delta) <= 1 && Ui->MouseButton(0))
				{
					HSV.h = Hue(Delta);
					HSV.s = length(Delta);
					Color = color_cast<ColorRGBA>(HSV);
				}
				Gr->TextureSet(m_Wheel);
				Gr->QuadsBegin();
				Gr->SetColor(1, 1, 1, 1);
				IGraphics::CQuadItem Disc(Center.Center().x, Center.Center().y, 2 * Radius, 2 * Radius);
				Gr->QuadsDraw(&Disc, 1);
				Gr->QuadsEnd();
				Gr->TextureClear();
				auto Pos = Center.Center() + direction((HSV.h - .5f) * Tau) * HSV.s * Radius;
				CUIRect{Pos.x - 5, Pos.y - 5, 10, 10}.Draw(ColorRGBA(1, 1, 1), IGraphics::CORNER_ALL, 5);
				CUIRect{Pos.x - 4, Pos.y - 4, 8, 8}.Draw(Color, IGraphics::CORNER_ALL, 4);
				char Hex[16];
				str_format(Hex, sizeof(Hex), "#%06X", Color.Pack(false));
				auto Sample = Row(Side);
				Sample.Draw(Color, IGraphics::CORNER_ALL, 4);
				if(Btn(5, Side, Hex))
					G->Input()->SetClipboardText(Hex);
				if(Btn(6, Side, "Paste HEX"))
				{
					auto Clip = G->Input()->GetClipboardText();
					auto *p = Clip.c_str();
					if(p && *p == '#')
						++p;
					unsigned Value;
					if(p && str_length(p) == 6 && std::strspn(p, "0123456789abcdefABCDEF") == 6 && std::sscanf(p, "%x", &Value) == 1)
						Color = ColorRGBA(Value);
				}
				const char *Labels[] = {"R", "G", "B", "H", "S", "V"};
				for(int i = 0; i < 6; i++)
				{
					int Max = i < 3 ? 255 : i == 3 ? 359 :
									 100;
					int V = round_to_int((i < 3 ? Color[i] : HSV[i - 3]) * Max), Old = V;
					Slider(7 + i, Side, Labels[i], V, 0, Max);
					if(V != Old)
					{
						if(i < 3)
							Color[i] = float(V) / Max;
						else
						{
							HSV[i - 3] = float(V) / Max;
							Color = color_cast<ColorRGBA>(HSV);
						}
					}
				}
				if(Btn(13, Side, "Apply UI color"))
				{
					g_Config.m_UiColor = color_cast<ColorHSLA>(Color.WithAlpha(.89f)).Pack(true);
					Remember();
				}
				if(Btn(14, Side, "Save theme palette"))
				{
					int i = 15;
					while(i <= 22 && *EroThemes::Slot(i))
						++i;
					if(i <= 22)
					{
						str_format(EroThemes::Slot(i), 96, "%06x%06x%06x%06x:Studio %d", P.m_Back.Pack(false), P.m_Panel.Pack(false), m_Edit.m_Start.Pack(false), m_Edit.m_End.Pack(false), i - 14);
						Remember();
						m_Status = EroThemes::Slot(i) + 25;
					}
					else
						m_Status = Localize("Palette slots full");
				}
				Text(G, Row(Side), m_Status.c_str(), 10);
				return;
			}
			if(!m_Loaded)
			{
				m_Layout = EroLayout::Parse(g_Config.m_EroLayout0);
				m_Loaded = true;
			}
			const char *Labels[] = {"Logo", "EroClient", "Play", "Demos", "Settings"};
			Text(G, Row(Tools), Localize("Main menu"), 14);
			for(int i = 0; i < 5; i++)
				if(Btn(i, Tools, Labels[i], i == m_Selected))
					m_Selected = i;
			if(Btn(5, Tools, "Snapping", m_Snap))
				m_Snap = !m_Snap;
			float WidthUI = Ui->Screen()->w * 600 / Ui->Screen()->h, Base = std::min(WidthUI - 32, g_Config.m_EroHomeWidth * .94f);
			float S = std::min(Center.w / WidthUI, Center.h / 600);
			CUIRect View{Center.Center().x - WidthUI * S / 2, Center.Center().y - 300 * S, WidthUI * S, 600 * S};
			View.Draw(P.m_Back, IGraphics::CORNER_ALL, 5);
			if(!Ui->MouseButton(0))
				m_Drag = -1;
			for(int i = 0; i < 5; i++)
			{
				auto &Item = m_Layout[i];
				auto Box = [&](int x, int y) { return EroLayout::Box({x, y, Item.m_Size}, i, WidthUI, Base, g_Config.m_EroHomePosition); };
				auto R = Box(Item.m_X, Item.m_Y);
				CUIRect B{View.x + R.x * S, View.y + R.y * S, R.w * S, R.h * S};
				if(Ui->MouseHovered(&B) && Ui->MouseButtonClicked(0))
				{
					m_Selected = m_Drag = i;
					m_Offset = Mouse - vec2(B.x, B.y);
				}
				if(m_Drag == i)
				{
					auto Min = Box(0, 0), Max = Box(100, 100);
					auto Value = [&](float V, float A, float Z) {int N=std::clamp(round_to_int(100*(V-A)/std::max(.01f,Z-A)),0,100);return m_Snap?EroLayout::Snap(N):N; };
					Item.m_X = Value((Mouse.x - m_Offset.x - View.x) / S, Min.x, Max.x);
					Item.m_Y = Value((Mouse.y - m_Offset.y - View.y) / S, Min.y, Max.y);
				}
				B.Draw(P.m_Accent.WithAlpha(m_Selected == i ? .8f : .23f), IGraphics::CORNER_ALL, 3);
				if(i == 0 && g_Config.m_EroMenuLogo)
					EroBg::DrawLogo(Gr, B.Center().x, B.y, B.h);
				else
					Text(G, B, Localize(Labels[i]), std::min(14.f, B.h * .63f), TEXTALIGN_MC);
			}
			auto &Item = m_Layout[m_Selected];
			Text(G, Row(Side), Localize(Labels[m_Selected]), 14);
			Slider(6, Side, "Scale", Item.m_Size, 80, 110);
			Slider(7, Side, "X", Item.m_X, -1, 100);
			Slider(8, Side, "Y", Item.m_Y, 0, 100);
			if(Btn(9, Side, "Apply", true))
				str_copy(g_Config.m_EroLayout0, EroLayout::Serialize(m_Layout).c_str());
			if(Btn(10, Side, "Cancel"))
				m_Loaded = false;
			if(Btn(11, Side, "Reset preview"))
				m_Layout = {};
			char *Slots[] = {g_Config.m_EroLayout1, g_Config.m_EroLayout2, g_Config.m_EroLayout3};
			auto SlotsRow = Row(Side);
			for(int i = 0; i < 3; i++)
			{
				CUIRect Cell;
				SlotsRow.VSplitLeft(Side.w / 3, &Cell, &SlotsRow);
				if(Button(G, Ids[12 + i], Cell, std::to_string(i + 1).c_str(), m_Slot == i))
				{
					m_Slot = i;
					m_Overwrite = false;
				}
			}
			if(Btn(15, Side, m_Overwrite ? "Confirm overwrite" : "Save preset"))
			{
				if(*Slots[m_Slot] && !m_Overwrite)
					m_Overwrite = true;
				else
				{
					str_copy(Slots[m_Slot], EroLayout::Serialize(m_Layout).c_str(), 128);
					m_Overwrite = false;
				}
			}
			if(*Slots[m_Slot] && Btn(16, Side, "Load preset"))
				m_Layout = EroLayout::Parse(Slots[m_Slot]);
		}
		IGraphics::CTextureHandle m_Wheel;
		int m_Selected = 2;
		bool m_Overwrite = false;
		vec2 m_Offset{}, m_Pan{}, m_Last{};
	};

	struct CStudio
	{
		CWorkshop m_Work;
		CStudioLab m_Lab;
		bool m_RestorePage = false, m_LibraryReady = false, m_InstalledOnly = false, m_Settings = false, m_Decor = true, m_Animate = true, m_ShowCurrent = false;
		int m_LocalPage = 0, m_Mode = 0, m_Zoom = 0;
		float m_VisualZoom = 1;
		std::string m_LastSearch;
		std::chrono::nanoseconds m_SearchAt{};
		std::optional<CAsset> m_OtherChoice;
		std::string m_OtherBytes;
		std::map<int, IGraphics::CTextureHandle> m_OtherSprites;
		int m_BrowseKind = SKIN, m_Eyes = -1;
		bool m_Compare = true;
		std::optional<CAsset> m_SkinChoice, m_WeaponChoice;
		std::string m_SkinBytes, m_WeaponBytes;
		bool m_Open = false, m_Dummy = false, m_Arena = false, m_HookMode = false;
		int m_Weapon = WEAPON_GUN, m_ShotWeapon = WEAPON_GUN;
		int m_Jumps = 0;
		float m_Attack = 10, m_HookTime = 10;
		float m_X = 0, m_Y = 0, m_VelY = 0;
		vec2 m_Aim{1, 0}, m_ShotAim{1, 0}, m_HookAim{1, 0}, m_ShotOrigin{};
		std::optional<CAsset> m_Asset;
		std::vector<CAsset> m_LocalChoices;
		unsigned m_Revision = 0;
		int m_FilterKind = -1;
		std::string m_FilterText;
		std::shared_ptr<IHttpRequest> m_Fetch;
		std::shared_ptr<CAssetValidation> m_Job;
		std::map<int, IGraphics::CTextureHandle> m_Sprites;
		std::optional<CSkin> m_Skin;
		const char *m_pStatus = "";

		void Close(CGameClient *G)
		{
			m_Work.Release(G);
			if(m_Work.m_Wheel.IsValid())
				G->Graphics()->UnloadTexture(&m_Work.m_Wheel);
			m_Lab.Release(G->Graphics());
			if(m_Fetch)
				m_Fetch->Abort();
			if(m_Job)
				m_Job->Abort();
			for(auto &Entry : m_Sprites)
				G->Graphics()->UnloadTexture(&Entry.second);
			for(auto &Entry : m_OtherSprites)
				G->Graphics()->UnloadTexture(&Entry.second);
			if(m_Skin)
			{
				m_Skin->m_OriginalSkin.Unload(G->Graphics());
				m_Skin->m_ColorableSkin.Unload(G->Graphics());
			}
			*this = CStudio{};
		}

		void Open(CGameClient *G, const CAsset *pAsset)
		{
			if(!m_Open)
			{
				m_InstalledOnly = Market.m_View == 1 || (pAsset && Market.m_Installed.count(pAsset->Key()));
				if(!pAsset)
				{
					m_Settings = EroMemory::Flag(54);
					m_InstalledOnly = EroMemory::Flag(55) || m_InstalledOnly || Market.m_View == 0;
					m_Zoom = EroMemory::Index(EroMemory::STUDIO_ZOOM, 2);
					m_Mode = EroMemory::Index(EroMemory::STUDIO_MODE, 5);
					m_HookMode = EroMemory::Flag(56);
					m_BrowseKind = EroMemory::Values[EroMemory::STUDIO_KIND] ? EroMemory::Index(EroMemory::STUDIO_KIND, NUM_KINDS) - 1 : SKIN;
					m_RestorePage = true;
				}
				m_Open = true;
				m_Dummy = g_Config.m_ClDummy;
			}
			if(m_Fetch)
				m_Fetch->Abort();
			if(m_Job)
				m_Job->Abort();
			m_Fetch.reset();
			m_Job.reset();
			if(!pAsset)
				return;
			m_Asset = *pAsset;
			if(pAsset->m_Local)
				m_InstalledOnly = true;
			m_BrowseKind = pAsset->m_Kind;
			if(pAsset->m_Kind == ENTITIES || pAsset->m_Kind == MAPART)
			{
				m_Lab.m_Open = true;
			}
			m_ShowCurrent = false;
			auto Bytes = ReadAsset(G->Storage(), *pAsset);
			if(Bytes.empty() && pAsset->m_Local)
			{
				m_pStatus = "A local preset resource is missing";
				return;
			}
			if(Bytes.empty())
				Bytes = Read(G->Storage(), "ero-market/cache/orig-" + pAsset->m_Hash + ".png", MAX_FILE);
			if(Bytes.empty())
				m_Fetch = CTeeDataProvider::Fetch(Market.m_Http, "https://teedata.net/databasev2" + pAsset->m_File, MAX_FILE);
			else
				Validate(G, std::move(Bytes));
			m_pStatus = "Loading studio asset";
		}

		void Validate(CGameClient *G, std::string Bytes)
		{
			m_Job = std::make_shared<CAssetValidation>(*m_Asset, std::move(Bytes));
			G->Engine()->AddJob(m_Job);
		}

		void Tick(CGameClient *G)
		{
			if(m_Fetch && m_Fetch->Done())
			{
				auto Bytes = CMarket::Result(m_Fetch);
				m_Fetch.reset();
				if(Bytes.empty())
					m_pStatus = "Download failed or incompatible PNG";
				else
					Validate(G, std::move(Bytes));
			}
			if(!m_Job || !m_Job->Done())
				return;
			auto Job = std::move(m_Job);
			if(Job->State() != IJob::STATE_DONE || !Job->m_Valid)
			{
				m_pStatus = "Invalid or incompatible PNG";
				return;
			}
			auto &Image = Job->m_Image;
			m_Work.Source(G, *m_Asset, Image);
			const bool Other = m_Asset->m_Kind != GAME && m_Asset->m_Kind != SKIN;
			auto &Sprites = Other ? m_OtherSprites : m_Sprites;
			if(Other)
			{
				for(auto &Entry : Sprites)
					G->Graphics()->UnloadTexture(&Entry.second);
				Sprites.clear();
				m_OtherChoice.reset();
				m_OtherBytes.clear();
			}
			auto Load = [&](const CDataSprite *pSprite) {
				if(!pSprite)
					return;
				int Id = int(pSprite - g_pData->m_aSprites);
				if(!Sprites.count(Id))
					Sprites.emplace(Id, G->Graphics()->LoadSpriteTexture(Image, std::nullopt, pSprite));
			};
			switch(m_Asset->m_Kind)
			{
			case GAME:
				for(auto &Entry : Sprites)
					G->Graphics()->UnloadTexture(&Entry.second);
				Sprites.clear();
				for(int Index = 0; Index < NUM_WEAPONS; ++Index)
				{
					const auto &Weapon = g_pData->m_Weapons.m_aId[Index];
					Load(Weapon.m_pSpriteBody);
					Load(Weapon.m_pSpriteProj);
					for(int I = 0; I < Weapon.m_NumSpriteMuzzles; ++I)
						Load(Weapon.m_aSpriteMuzzles[I]);
				}
				Load(&g_pData->m_aSprites[SPRITE_HOOK_HEAD]);
				Load(&g_pData->m_aSprites[SPRITE_HOOK_CHAIN]);
				break;
			case SKIN:
			{
				auto Skin = G->m_Skins.CreateStudioSkin(std::move(Image));
				if(Skin)
				{
					if(m_Skin)
					{
						m_Skin->m_OriginalSkin.Unload(G->Graphics());
						m_Skin->m_ColorableSkin.Unload(G->Graphics());
					}
					m_Skin = std::move(Skin);
					m_SkinChoice = m_Asset;
					m_SkinBytes = Job->m_Bytes;
				}
				break;
			}
			case PARTICLES:
				for(int Id : {SPRITE_PART_BALL, SPRITE_PART_SMOKE, SPRITE_PART_HIT01, SPRITE_PART_AIRJUMP, SPRITE_PART_SPLAT01})
					Load(&g_pData->m_aSprites[Id]);
				break;
			case EMOTES:
				for(int I = 0; I < 16; ++I)
					Load(&g_pData->m_aSprites[SPRITE_OOP + I]);
				break;
			case MAPART:
			case CURSOR:
			case ENTITIES:
				m_Lab.SetTiles(G->Graphics(), Image, LabAtlas(*m_Asset));
				Sprites.emplace(-1, G->Graphics()->LoadTextureRawMove(Image, 0, m_Asset->m_Name.c_str()));
				break;
			}
			if(!m_Asset->m_Local && !Market.m_Installed.count(m_Asset->Key()))
				Market.Cache(G, "ero-market/cache/orig-" + m_Asset->m_Hash + ".png", Job->m_Bytes);
			const bool Ready = std::any_of(Sprites.begin(), Sprites.end(), [](const auto &Entry) { return Entry.second.IsValid() && !Entry.second.IsNullTexture(); });
			if(!Ready && !m_Skin)
				Sprites.clear();
			if(m_Asset->m_Kind == GAME)
			{
				m_WeaponChoice = Ready ? m_Asset : std::nullopt;
				m_WeaponBytes = Ready ? std::move(Job->m_Bytes) : std::string();
			}
			if(Other && Ready)
			{
				m_OtherChoice = m_Asset;
				m_OtherBytes = std::move(Job->m_Bytes);
			}
			m_pStatus = (m_Asset->m_Kind == SKIN ? bool(m_Skin) : Ready) ? "" : "Texture upload failed";
		}

		bool Confirm(CGameClient *G)
		{
			if(m_Fetch || m_Job || Market.Busy())
				return false;
			if(m_SkinChoice && g_Config.m_ClVanillaSkinsOnly)
			{
				m_pStatus = "Disable vanilla-only skins to apply";
				return false;
			}
			auto Save = [&](const std::optional<CAsset> &Choice, const std::string &Bytes) {
				if(!Choice)
					return true;
				auto *Storage = G->Storage();
				if(Choice->m_Local || Storage->FileExists(Choice->Path().c_str(), IStorage::TYPE_SAVE))
					return ReadAsset(Storage, *Choice) == Bytes;
				if(!Store(Storage, Choice->Path(), Bytes))
					return false;
				Market.Remember(G, *Choice);
				Market.m_Installed.insert(Choice->Key());
				return true;
			};
			if(!Save(m_SkinChoice, m_SkinBytes) || !Save(m_WeaponChoice, m_WeaponBytes) || !Save(m_OtherChoice, m_OtherBytes))
			{
				m_pStatus = "Cannot save file";
				return false;
			}
			CImageInfo Image;
			if(m_OtherChoice && (!Decode(m_OtherBytes, Image, &*m_OtherChoice) || !Market.ApplyValidated(G, *m_OtherChoice, Image)))
			{
				m_pStatus = "Invalid or incompatible PNG";
				return false;
			}
			if(m_WeaponChoice)
				Market.ApplyValidated(G, *m_WeaponChoice, Image);
			if(m_SkinChoice)
				Market.ApplyValidated(G, *m_SkinChoice, Image, m_Dummy);
			return true;
		}

		void Render(CGameClient *G, CUIRect Area)
		{
			Tick(G);
			const auto Palette = EroBrowserStyle::Palette();
			const auto Panel = Palette.m_Panel;
			const auto Border = EroThemes::Blend(Panel, Palette.m_Text, .10f);
			const auto Accent = Palette.m_Accent;
			auto Frame = [&](CUIRect Rect) {
				Rect.Draw(Border, IGraphics::CORNER_ALL, 10);
				Rect.Margin(.8f, &Rect);
				Rect.Draw(Panel, IGraphics::CORNER_ALL, 9);
			};
			static CButtonContainer s_Apply, s_Favorite, s_Settings, s_Online, s_Installed, s_Tabs[5], s_Back, s_Sounds, s_Cursor;
			static CButtonContainer s_Categories[NUM_KINDS], s_Prev, s_Next, s_Thumbnails[PAGE_SIZE], s_Modes[6], s_Weapons[NUM_WEAPONS], s_Eyes, s_Dummy, s_Scene, s_Zoom, s_Compare, s_Arena, s_Lab;
			CUIRect Title, Options, Weapons, Footer, B;
			m_Work.Tick(G);
			Area.HSplitTop(33, &Title, &Area);
			Title.VSplitLeft(83, &B, &Title);
			if(Button(G, s_Back, B, "Market", false, FontIcon::CHEVRON_LEFT))
			{
				Close(G);
				return;
			}
			const char *Tabs[] = {"Resources", "Textures", "Colors", "Interface", "My sets"};
			const char *IconsTab[] = {FontIcon::LAYER_GROUP, FontIcon::IMAGE, FontIcon::STAR, FontIcon::GEAR, FontIcon::FOLDER};
			float TabWidth = Title.w / 5;
			for(int i = 0; i < 5; i++)
			{
				Title.VSplitLeft(TabWidth, &B, &Title);
				if(Button(G, s_Tabs[i], B, Localize(Tabs[i]), m_Work.m_Tab == i, TabWidth > 95 ? IconsTab[i] : nullptr))
				{
					m_Work.m_Tab = i;
					m_Work.m_Sounds = false;
					m_Work.m_Drag = -1;
					m_Work.m_Select = false;
				}
			}
			Area.HSplitTop(5, nullptr, &Area);
			if(m_Work.m_Tab == 1 && (m_Fetch || m_Job))
			{
				Text(G, Area, Localize("Loading studio asset"), 14, TEXTALIGN_MC);
				return;
			}
			if(m_Work.m_Tab || m_Work.m_Sounds)
			{
				m_Work.Render(G, Area);
				return;
			}
			CUIRect Nav, Library, Inspector;
			Area.VSplitLeft(std::clamp(Area.w * .132f, 74.f, 113.f), &Nav, &Area);
			Area.VSplitLeft(6, nullptr, &Area);
			Area.VSplitLeft(std::clamp(Area.w * .195f, 103.f, 160.f), &Library, &Area);
			Area.VSplitLeft(7, nullptr, &Area);
			Area.VSplitRight(std::clamp(Area.w * .36f, 122.f, 195.f), &Area, &Inspector);
			Area.VSplitRight(7, &Area, nullptr);
			Frame(Nav);
			Frame(Library);
			Frame(Area);
			Frame(Inspector);
			Nav.Margin(5, &Nav);
			Library.Margin(7, &Library);
			Area.Margin(7, &Area);
			Inspector.Margin(8, &Inspector);
			const int Categories[] = {SKIN, GAME, CURSOR, EMOTES, PARTICLES, ENTITIES, MAPART};
			const char *Labels[] = {"Skins", "Weapons", "Hook Preview", "Emoticons", "Particles", "Entities", "Backgrounds"};
			const char *Icons[] = {FontIcon::USER, FontIcon::DICE_ONE, FontIcon::LAYER_GROUP, FontIcon::HEART, FontIcon::STAR, FontIcon::MAP, FontIcon::IMAGE};
			auto Query = [&]() {
				Market.m_View = m_InstalledOnly ? 1 : 0;
				Market.m_Dirty = true;
				Market.m_LocalPage = 0;
				Market.m_Kind = m_BrowseKind;
				Market.m_Page = 1;
				if(m_InstalledOnly)
					Market.Scan(G);
				Market.Page(G, !m_InstalledOnly);
				m_LocalPage = 0;
			};
			if(!m_LibraryReady)
			{
				m_LibraryReady = true;
				Query();
			}
			for(int I = 0; I < NUM_KINDS; ++I)
			{
				Nav.HSplitTop(26, &B, &Nav);
				const int Kind = Categories[I];
				const bool Active = Kind == CURSOR ? m_HookMode : Kind == m_BrowseKind;
				if(Button(G, s_Categories[I], B, Localize(Labels[I]), Active, Icons[I]))
				{
					if(Kind == CURSOR)
					{
						m_HookMode = !m_HookMode;
						m_HookTime = -1;
					}
					else
					{
						m_BrowseKind = Kind;
						if(Kind == ENTITIES || Kind == MAPART)
							m_Lab.m_Open = true;
						Query();
					}
				}
			}
			Nav.HSplitBottom(30, &Nav, &B);
			if(Button(G, s_Lab, B, Localize("Test Lab"), m_Lab.m_Open))
				m_Lab.m_Open = !m_Lab.m_Open;
			Nav.HSplitTop(26, &B, &Nav);
			if(Button(G, s_Cursor, B, Localize("Cursors"), m_BrowseKind == CURSOR))
			{
				m_BrowseKind = CURSOR;
				m_Lab.m_Open = false;
				Query();
			}
			Nav.HSplitTop(26, &B, &Nav);
			if(Button(G, s_Sounds, B, Localize("Sounds")))
				m_Work.m_Sounds = true;
			Nav.HSplitBottom(28, nullptr, &B);
			if(Button(G, s_Settings, B, Localize("Settings"), m_Settings))
				m_Settings = !m_Settings;
			Library.HSplitTop(23, &B, &Library);
			Text(G, B, Localize(CATEGORIES[m_BrowseKind].m_pLabel), 16);
			Library.HSplitTop(24, &B, &Library);
			CUIRect OnlineTab, Installed;
			B.VSplitMid(&OnlineTab, &Installed, 1);
			if(Button(G, s_Online, OnlineTab, Localize("Catalog"), !m_InstalledOnly))
			{
				m_InstalledOnly = false;
				Query();
			}
			if(Button(G, s_Installed, Installed, Localize("Library"), m_InstalledOnly))
			{
				m_InstalledOnly = true;
				Query();
			}
			Library.HSplitTop(24, &B, &Library);
			auto &SearchInput = m_InstalledOnly ? Market.m_LocalSearch : Market.m_Search;
			SearchInput.SetEmptyText(Localize("Search"));
			G->Ui()->DoEditBox(&SearchInput, &B, 11, IGraphics::CORNER_ALL, {}, &SECONDARY);
			if(m_LastSearch != SearchInput.GetString())
			{
				m_LastSearch = SearchInput.GetString();
				m_SearchAt = time_get_nanoseconds() + std::chrono::milliseconds(420);
			}
			if(m_SearchAt.count() && time_get_nanoseconds() >= m_SearchAt)
			{
				m_SearchAt = {};
				Query();
			}
			Library.HSplitTop(5, nullptr, &Library);
			CUIRect Pager;
			Library.HSplitBottom(24, &Library, &Pager);
			const int Columns = m_BrowseKind == SKIN ? 3 : 2;
			const float Cell = Library.w / Columns;
			const float Row = Cell + 13;
			const int Rows = std::max(1, int(Library.h / Row));
			const int PerView = std::min(PAGE_SIZE, Rows * Columns);
			int Count = 0;
			std::array<const CAsset *, PAGE_SIZE> apVisible{};
			const auto Collect = [&](const CAsset &Asset) {
				if(Count >= m_LocalPage * PerView && Count < (m_LocalPage + 1) * PerView)
					apVisible[Count % PerView] = &Asset;
				++Count;
			};
			if(m_InstalledOnly)
			{
				if(m_FilterKind != m_BrowseKind || m_FilterText != m_LastSearch || m_Revision != Market.m_Revision)
				{
					m_LocalChoices.clear();
					m_FilterKind = m_BrowseKind;
					m_FilterText = m_LastSearch;
					m_Revision = Market.m_Revision;
					m_LocalPage = 0;
					for(const auto &[Key, Asset] : Market.m_Library)
						if(Asset.m_Kind == m_BrowseKind && Market.m_Installed.count(Key) && Matches(Asset, m_LastSearch.c_str()))
							m_LocalChoices.push_back(Asset);
				}
				Count = int(m_LocalChoices.size());
				if(m_RestorePage && Count)
				{
					m_LocalPage = std::min(EroMemory::Index(EroMemory::STUDIO_LOCAL, 10000), (Count - 1) / PerView);
					m_RestorePage = false;
				}
				for(int I = 0; I < PerView && m_LocalPage * PerView + I < Count; ++I)
					apVisible[I] = &m_LocalChoices[m_LocalPage * PerView + I];
			}
			else
				for(const auto &Asset : Market.m_Items)
					Collect(Asset);
			for(int I = 0; I < PerView && apVisible[I]; ++I)
			{
				const auto &Asset = *apVisible[I];
				CUIRect Card{Library.x + (I % Columns) * Cell, Library.y + (I / Columns) * Row, Cell, Row};
				Card.Margin(2, &Card);
				const bool IsSelected = m_Asset && m_Asset->Key() == Asset.Key();
				Card.Draw(IsSelected ? Accent : Border, IGraphics::CORNER_ALL, 5);
				Card.Margin(1, &Card);
				Card.Draw(G->Ui()->MouseHovered(&Card) ? Border : SECONDARY, IGraphics::CORNER_ALL, 4);
				CUIRect Caption, Picture;
				Card.HSplitBottom(m_BrowseKind == SKIN ? 13 : 24, &Picture, &Caption);
				if(Market.m_Queue.size() < PAGE_SIZE && !Market.m_Textures.count(Asset.Key()) && Market.m_TriedLocal.insert(Asset.Key()).second)
					Market.m_Queue.push_back(Asset);
				Sample(G, Asset, Picture, false);
				CUIRect Author;
				Caption.HSplitTop(12, &Caption, &Author);
				SLabelProperties Label;
				Label.m_MaxWidth = Caption.w - 2;
				Label.m_EllipsisAtEnd = true;
				G->Ui()->DoLabel(&Caption, Asset.m_Name.c_str(), 9, TEXTALIGN_MC, Label);
				if(m_BrowseKind != SKIN)
					G->Ui()->DoLabel(&Author, Asset.m_Author.c_str(), 8, TEXTALIGN_MC, Label);
				if(G->Ui()->DoButtonLogic(&s_Thumbnails[I], IsSelected, &Card, BUTTONFLAG_LEFT))
					Open(G, &Asset);
			}
			Pager.VSplitLeft(23, &B, &Pager);
			const bool Prev = Button(G, s_Prev, B, "‹");
			Pager.VSplitRight(23, &Pager, &B);
			const bool Next = Button(G, s_Next, B, "›");
			const int RemotePages = std::max(1, (Market.m_Total + PAGE_SIZE - 1) / PAGE_SIZE);
			const int SubPages = std::max(1, (Count + PerView - 1) / PerView);
			char aPage[48];
			str_format(aPage, sizeof(aPage), "%d / %d", m_LocalPage + 1 + (m_InstalledOnly ? 0 : (Market.m_Page - 1) * ((PAGE_SIZE + PerView - 1) / PerView)), m_InstalledOnly ? SubPages : (RemotePages - 1) * ((PAGE_SIZE + PerView - 1) / PerView) + std::max(1, ((Market.m_Total - 1) % PAGE_SIZE + PerView) / PerView));
			Text(G, Pager, aPage, 10, TEXTALIGN_MC);
			if(m_InstalledOnly && !m_RestorePage)
				EroMemory::Values[EroMemory::STUDIO_LOCAL] = m_LocalPage;
			const int OldPage = m_LocalPage;
			const int Scroll = G->Ui()->MouseHovered(&Library) ? int(G->Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN)) - int(G->Input()->KeyPress(KEY_MOUSE_WHEEL_UP)) : 0;
			if((Prev || Scroll < 0) && m_LocalPage > 0)
				--m_LocalPage;
			else if((Next || Scroll > 0) && m_LocalPage + 1 < SubPages)
				++m_LocalPage;
			else if(!m_InstalledOnly && !Market.m_Catalog && Market.m_Query.empty() && ((Prev && Market.m_Page > 1) || (Next && Market.m_Page < RemotePages)))
			{
				Market.m_Page += Prev ? -1 : 1;
				Market.Page(G, true);
				m_LocalPage = 0;
			}
			if(OldPage != m_LocalPage)
				Market.DropPreviews(G);
			Inspector.HSplitBottom(32, &Inspector, &Footer);
			Footer.VSplitMid(&Footer, &B, 4);
			static CButtonContainer s_Cancel;
			if(Button(G, s_Cancel, Footer, Localize("Cancel")))
			{
				Close(G);
				return;
			}
			if(m_Asset && Button(G, s_Favorite, B, Localize(Market.m_Favorites.count(m_Asset->Key()) ? "★" : "☆")))
				ToggleFavorite(G, *m_Asset);
			Inspector.HSplitBottom(39, &Inspector, &Footer);
			if((m_SkinChoice || m_WeaponChoice || m_OtherChoice) && Button(G, s_Apply, Footer, Localize("Apply"), true) && Confirm(G))
			{
				Close(G);
				return;
			}
			Inspector.HSplitTop(23, &B, &Inspector);
			Text(G, B, Localize("Selected resource"), 15);
			if(m_Asset)
			{
				Inspector.HSplitTop(68, &B, &Inspector);
				Sample(G, *m_Asset, B, false);
				for(const auto &Line : {m_Asset->m_Name, m_Asset->m_Author, std::string(Localize(CATEGORIES[m_Asset->m_Kind].m_pLabel)), std::string(Localize(Market.m_Installed.count(m_Asset->Key()) ? "Installed" : "Catalog"))})
				{
					Inspector.HSplitTop(17, &B, &Inspector);
					SLabelProperties Label;
					Label.m_MaxWidth = B.w;
					Label.m_EllipsisAtEnd = true;
					G->Ui()->DoLabel(&B, Line.c_str(), 11, TEXTALIGN_ML, Label);
				}
			}
			Inspector.HSplitTop(20, &B, &Inspector);
			Text(G, B, Localize("Player colors"), 12);
			Inspector.HSplitTop(22, &B, &Inspector);
			const bool Colored = m_Dummy ? g_Config.m_ClDummyUseCustomColor : g_Config.m_ClPlayerUseCustomColor;
			const unsigned aColors[] = {m_Dummy ? g_Config.m_ClDummyColorBody : g_Config.m_ClPlayerColorBody, m_Dummy ? g_Config.m_ClDummyColorFeet : g_Config.m_ClPlayerColorFeet};
			for(auto Color : aColors)
			{
				CUIRect Swatch;
				B.VSplitLeft(26, &Swatch, &B);
				Swatch.Margin(2, &Swatch);
				Swatch.Draw(Colored ? color_cast<ColorRGBA>(ColorHSLA(Color).UnclampLighting(ColorHSLA::DARKEST_LGT)) : INK, IGraphics::CORNER_ALL, 4);
			}
			Inspector.HSplitTop(25, &B, &Inspector);
			if(Button(G, s_Compare, B, Localize(m_Compare ? "Compare" : m_ShowCurrent ? "Current" :
												    "Trying on"),
				   m_Compare))
			{
				if(m_Compare)
				{
					m_Compare = false;
					m_ShowCurrent = true;
				}
				else if(m_ShowCurrent)
					m_ShowCurrent = false;
				else
					m_Compare = true;
			}
			Inspector.HSplitTop(25, &B, &Inspector);
			const char *apEyes[] = {"Normal", "Pain", "Happy", "Surprise", "Angry", "Blink"};
			if(Button(G, s_Eyes, B, Localize(m_Eyes < 0 ? "Player eyes" : apEyes[m_Eyes])))
				m_Eyes = m_Eyes == 5 ? -1 : m_Eyes + 1;
			Inspector.HSplitTop(25, &B, &Inspector);
			if(Button(G, s_Dummy, B, Localize(m_Dummy ? "Dummy" : "Player")))
				m_Dummy = !m_Dummy;
			if(m_Settings && m_Lab.m_Open)
			{
				static CButtonContainer s_Light, s_Brightness, s_Saturation, s_Layers[3];
				Inspector.HSplitTop(21, &B, &Inspector);
				if(Button(G, s_Light, B, Localize(m_Lab.m_Light ? "Light environment" : "Dark environment")))
					m_Lab.m_Light = !m_Lab.m_Light;
				Inspector.HSplitTop(21, &B, &Inspector);
				const std::string Brightness = std::string(Localize("Brightness")) + " " + std::to_string(m_Lab.m_Brightness + 1) + "/5";
				if(Button(G, s_Brightness, B, Brightness.c_str()))
					m_Lab.m_Brightness = (m_Lab.m_Brightness + 1) % 5;
				Inspector.HSplitTop(21, &B, &Inspector);
				const std::string Saturation = std::string(Localize("Saturation")) + " " + std::to_string(m_Lab.m_Saturation + 1) + "/5";
				if(Button(G, s_Saturation, B, Saturation.c_str()))
					m_Lab.m_Saturation = (m_Lab.m_Saturation + 1) % 5;
				Inspector.HSplitTop(22, &B, &Inspector);
				const float LayerWidth = B.w / 3;
				for(int I = 0; I < 3; ++I)
				{
					CUIRect Layer;
					B.VSplitLeft(LayerWidth, &Layer, &B);
					const std::string Label = std::to_string(I + 1);
					if(Button(G, s_Layers[I], Layer, Label.c_str(), m_Lab.m_aLayers[I]))
						m_Lab.m_aLayers[I] = !m_Lab.m_aLayers[I];
				}
			}
			else if(m_Settings)
			{
				Inspector.HSplitTop(25, &B, &Inspector);
				if(Button(G, s_Scene, B, Localize(m_Decor ? "Night scene" : "Neutral scene"), m_Decor))
					m_Decor = !m_Decor;
				Inspector.HSplitTop(25, &B, &Inspector);
				if(Button(G, s_Arena, B, Localize("Test arena"), m_Arena))
				{
					m_Arena = !m_Arena;
					m_X = m_Y = m_VelY = 0;
					m_Jumps = 0;
				}
				Inspector.HSplitTop(25, &B, &Inspector);
				static CButtonContainer s_Animation;
				if(Button(G, s_Animation, B, Localize("Animations"), m_Animate))
					m_Animate = !m_Animate;
			}
			if(*m_pStatus)
			{
				Inspector.HSplitTop(21, &B, &Inspector);
				Text(G, B, Localize(m_pStatus), 10);
			}
			Area.HSplitBottom(28, &Area, &Options);
			Area.HSplitBottom(44, &Area, &Weapons);
			const char *apModes[] = {"Idle", "Run", "Jump", "Fire", "Hook", "Fall"};
			Options.VSplitRight(43, &Options, &B);
			const char *apZoom[] = {"1.0x", "1.2x", "0.8x"};
			if(Button(G, s_Zoom, B, apZoom[m_Zoom]))
				m_Zoom = (m_Zoom + 1) % 3;
			const float ModeWidth = Options.w / 6;
			for(int I = 0; I < 6; ++I)
			{
				Options.VSplitLeft(ModeWidth, &B, &Options);
				if(Button(G, s_Modes[I], B, Localize(apModes[I]), m_Mode == I))
				{
					m_Mode = I;
					m_Attack = I == 3 ? -1 : 10;
					m_HookTime = I == 4 ? -1 : 10;
					m_HookMode = I == 4;
				}
			}
			const char *apNames[] = {"Hammer", "Pistol", "Shotgun", "Grenade", "Laser", "Ninja"};
			const float WeaponWidth = Weapons.w / float(NUM_WEAPONS);
			for(int I = 0; I < NUM_WEAPONS; ++I)
			{
				Weapons.VSplitLeft(WeaponWidth, &B, &Weapons);
				B.Margin(2, &B);
				B.Draw(I == m_Weapon ? Accent.WithAlpha(.35f) : SECONDARY, IGraphics::CORNER_ALL, 6);
				CUIRect Name;
				B.HSplitBottom(14, nullptr, &Name);
				auto Tex = G->m_GameSkin.m_aSpriteWeapons[I];
				const int Sprite = int(g_pData->m_Weapons.m_aId[I].m_pSpriteBody - g_pData->m_aSprites);
				if(!m_ShowCurrent && m_WeaponChoice && m_Sprites.count(Sprite))
					Tex = m_Sprites.at(Sprite);
				auto *Gr = G->Graphics();
				Gr->TextureSet(Tex);
				Gr->QuadsBegin();
				Gr->SetColor(1, 1, 1, 1);
				float Width, Height;
				Gr->GetSpriteScale(g_pData->m_Weapons.m_aId[I].m_pSpriteBody, Width, Height);
				const float Fit = std::min(B.w * .66f, 23.f);
				IGraphics::CQuadItem Quad(B.Center().x, B.y + 12, Fit * Width, Fit * Height);
				Gr->QuadsDraw(&Quad, 1);
				Gr->QuadsEnd();
				Gr->TextureClear();
				Text(G, Name, Localize(apNames[I]), 9, TEXTALIGN_MC);
				if(G->Ui()->DoButtonLogic(&s_Weapons[I], I == m_Weapon, &B, BUTTONFLAG_LEFT))
				{
					m_Weapon = I;
					m_Attack = 10;
				}
			}
			Area.Margin(2, &Area);
			const bool Lab = m_Lab.m_Open;
			const CAsset *pEnvironment = m_OtherChoice && (m_OtherChoice->m_Kind == MAPART || m_OtherChoice->m_Kind == ENTITIES) ? &*m_OtherChoice : nullptr;
			const auto LabTexture = pEnvironment && m_OtherSprites.count(-1) ? m_OtherSprites.at(-1) : IGraphics::CTextureHandle();
			bool CompareEnvironment = false;
			CUIRect Left, Right;
			if(Lab)
			{
				CUIRect Toolbar;
				Area.HSplitTop(27, &Toolbar, &Area);
				m_Lab.Toolbar(G, Toolbar, pEnvironment);
				CompareEnvironment = pEnvironment && m_Compare && !m_ShowCurrent &&
						     (m_Lab.m_Background ? pEnvironment->m_Kind == MAPART : LabAtlas(*pEnvironment) != ELabAtlas::UNVERIFIED);
				CUIRect CameraHint;
				Area.HSplitBottom(15, &Area, &CameraHint);
				Text(G, CameraHint, Localize("Middle mouse: pan · Wheel: zoom"), 9, TEXTALIGN_MC);
				m_Lab.Camera(G, Area);
				if(m_Lab.m_Atlas && pEnvironment)
				{
					m_Lab.DrawAtlas(G, Area, LabTexture, pEnvironment->m_Width, pEnvironment->m_Height);
					return;
				}
				if(!m_Lab.m_Background && pEnvironment && LabAtlas(*pEnvironment) == ELabAtlas::UNVERIFIED && !m_ShowCurrent)
				{
					CUIRect Warning;
					Area.HSplitBottom(21, &Area, &Warning);
					Text(G, Warning, Localize("Unknown tile layout. Use Atlas or Backgrounds."), 10, TEXTALIGN_MC);
				}
				Area.VSplitMid(&Left, &Right, 2);
				if(m_Lab.m_Background)
				{
					const bool Selected = pEnvironment && pEnvironment->m_Kind == MAPART && !m_ShowCurrent;
					if(CompareEnvironment && Selected)
					{
						G->Ui()->ClipEnable(&Left);
						m_Lab.DrawBackground(G, Area, Market.m_BackdropTexture, Market.m_BackdropWidth, Market.m_BackdropHeight);
						G->Ui()->ClipDisable();
						G->Ui()->ClipEnable(&Right);
					}
					m_Lab.DrawBackground(G, Area, Selected ? LabTexture : Market.m_BackdropTexture,
						Selected ? pEnvironment->m_Width : Market.m_BackdropWidth, Selected ? pEnvironment->m_Height : Market.m_BackdropHeight);
					if(CompareEnvironment && Selected)
						G->Ui()->ClipDisable();
				}
				else
				{
					const auto Tint = m_Lab.BackdropTint();
					const float Light = m_Lab.m_Light ? .81f : .29f;
					Area.Draw(Tint.Multiply(Light).WithAlpha(1), IGraphics::CORNER_ALL, 6);
				}
			}
			else
				DrawStudioBackdrop(G, Area, m_Decor && !g_Config.m_EroQuiet, m_Animate && !g_Config.m_EroReduceFlash);

			const bool Hover = G->Ui()->MouseHovered(&Area);
			const float Dt = std::clamp(G->Client()->RenderFrameTime(), 0.f, .04f);
			const float aZoom[] = {1.f, 1.20f, .80f};
			m_VisualZoom = m_Animate ? mix(m_VisualZoom, aZoom[m_Zoom], std::min(1.f, Dt * 13)) : aZoom[m_Zoom];
			const float Scale = std::min(Area.w / (Lab ? 430.f : 235.f), Area.h / (Lab ? 260.f : 145.f)) * m_VisualZoom;
			if(Scale <= 0)
				return;
			const vec2 Size(Area.w / Scale, Area.h / Scale);
			const float Floor = Size.y * .78f;
			const float CameraZoom = Lab && !m_Lab.m_Background ? m_Lab.m_Zoom : 1.f;
			const vec2 CameraOffset = Lab && !m_Lab.m_Background ? Size * .5f * (1.f - 1.f / CameraZoom) - m_Lab.m_Pan / (Scale * CameraZoom) : vec2(0, 0);
			const bool Online = G->Client()->State() == IClient::STATE_ONLINE;
			const int ClientId = Online ? G->m_aLocalIds[m_Dummy] : -1;
			const bool Live = in_range(ClientId, MAX_CLIENTS - 1) && G->m_aClients[ClientId].m_Active;
			const bool Custom = m_Dummy ? g_Config.m_ClDummyUseCustomColor : g_Config.m_ClPlayerUseCustomColor;
			const int Body = m_Dummy ? g_Config.m_ClDummyColorBody : g_Config.m_ClPlayerColorBody;
			const int Feet = m_Dummy ? g_Config.m_ClDummyColorFeet : g_Config.m_ClPlayerColorFeet;
			int Emote = m_Dummy ? g_Config.m_ClDummyDefaultEyes : g_Config.m_ClPlayerDefaultEyes;
			CTeeRenderInfo Info;
			if(Live)
			{
				Info = G->m_aClients[ClientId].m_RenderInfo;
				if(G->m_Snap.m_aCharacters[ClientId].m_Active)
					Emote = G->m_aClients[ClientId].m_RenderCur.m_Emote;
			}
			else
			{
				Info.Apply(G->m_Skins.Find(m_Dummy ? g_Config.m_ClDummySkin : g_Config.m_ClPlayerSkin));
				Info.ApplyColors(Custom, Body, Feet);
			}
			const auto OriginalInfo = Info;
			if(m_Eyes >= 0)
				Emote = m_Eyes;
			if(m_Skin && !m_ShowCurrent)
			{
				Info.m_aSixup[g_Config.m_ClDummy].Reset();
				const auto BodyColor = Info.m_ColorBody, FeetColor = Info.m_ColorFeet;
				const bool UseSkinColors = Info.m_CustomColoredSkin;
				Info.Apply(&*m_Skin);
				Info.m_ColorBody = BodyColor;
				Info.m_ColorFeet = FeetColor;
				Info.m_CustomColoredSkin = UseSkinColors;
			}
			const int Move = m_Mode == 1 ? (m_Aim.x < 0 ? -1 : 1) : m_Arena && Hover ? int(G->Input()->KeyIsPressed(KEY_D)) - int(G->Input()->KeyIsPressed(KEY_A)) :
												   0;
			bool Jump = false;
			if(m_Arena)
			{
				m_X = std::clamp(m_X + Move * 170.f * Dt, -Size.x * .40f, Size.x * .40f);
				if(Hover && G->Input()->KeyPress(KEY_SPACE) && m_Jumps < 2)
				{
					Jump = m_Jumps == 1;
					++m_Jumps;
					m_VelY = -275;
				}
				m_VelY += 700 * Dt;
				m_Y += m_VelY * Dt;
				if(m_Y >= 0)
				{
					m_Y = m_VelY = 0;
					m_Jumps = 0;
				}
			}
			const bool CompareActive = m_Compare && !m_Arena && (!Lab || m_Lab.m_ShowTee) && (m_SkinChoice || m_WeaponChoice || CompareEnvironment);
			if(CompareActive)
			{
				CUIRect Before, After;
				Area.VSplitMid(&Before, &After, 8);
				const float LabelHeight = 21;
				Before.HSplitTop(LabelHeight, &Before, nullptr);
				After.HSplitTop(LabelHeight, &After, nullptr);
				Text(G, Before, Localize("Current"), 12, TEXTALIGN_MC);
				Text(G, After, Localize("Trying on"), 12, TEXTALIGN_MC);
			}
			vec2 Pos(Size.x * (CompareActive ? .74f : .5f) + m_X + (m_Mode == 1 && m_Animate ? std::sin(float(time_get() % time_freq()) / time_freq() * 2 * pi) * 18.f : 0.f), ((m_Arena || Lab) ? Floor - 29 : Size.y * .75f) + m_Y - (m_Mode == 2 ? std::abs(std::sin(float(time_get() % time_freq()) / time_freq() * pi)) * 29.f : m_Mode == 5 ? (1.f - float(time_get() % time_freq()) / time_freq()) * 57.f :
																																												0.f));
			if(Hover)
			{
				const vec2 Delta = (G->Ui()->MousePos() - vec2(Area.x, Area.y)) / (Scale * CameraZoom) + CameraOffset - Pos;
				if(length(Delta) > 1)
					m_Aim = normalize(Delta);
				int Step = int(G->Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN)) - int(G->Input()->KeyPress(KEY_MOUSE_WHEEL_UP));
				if(Step && !Lab)
				{
					m_Weapon = (m_Weapon + Step + NUM_WEAPONS) % NUM_WEAPONS;
					m_Attack = 10;
				}
				if(G->Ui()->MouseButtonClicked(0))
				{
					if(m_HookMode)
						m_HookTime = -1;
					else
						m_Attack = -1;
				}
				if(G->Ui()->MouseButtonClicked(1))
					m_HookTime = -1;
			}
			if(m_Attack < 0)
			{
				m_Attack = 0;
				m_ShotOrigin = Pos + m_Aim * 34;
				m_ShotAim = m_Aim;
				m_ShotWeapon = m_Weapon;
			}
			if(m_HookTime < 0)
			{
				m_HookTime = 0;
				m_HookAim = m_Aim;
			}
			const float HookFraction = std::clamp(std::min(m_HookTime * 6.f, (.75f - m_HookTime) * 6.f), 0.f, 1.f);
			const vec2 Hook = Pos + m_HookAim * HookFraction * std::min(155.f, Size.y * .55f);
			const auto Texture = [&](int Id, IGraphics::CTextureHandle Fallback) {
				if(m_ShowCurrent)
					return Fallback;
				const auto &Sprites = m_OtherSprites.count(Id) ? m_OtherSprites : m_Sprites;
				auto It = Sprites.find(Id);
				return It != Sprites.end() && It->second.IsValid() && !It->second.IsNullTexture() ? It->second : Fallback;
			};

			G->Ui()->ClipEnable(&Area);
			auto *Gr = G->Graphics();
			const auto Previous = Gr->GetScreen();
			const float ViewScale = Scale * CameraZoom;
			const CScreenRect Scene = CScreenRect(-Area.x / ViewScale, -Area.y / ViewScale, G->Ui()->Screen()->w / ViewScale, G->Ui()->Screen()->h / ViewScale).Move(CameraOffset);
			Gr->MapScreen(Scene);
			auto Draw = [&](IGraphics::CTextureHandle Tex, vec2 At, float W, float H, float Rotation, ColorRGBA Color = ColorRGBA(1, 1, 1, 1)) {
				Gr->TextureSet(Tex);
				Gr->QuadsBegin();
				Gr->SetColor(Color);
				Gr->QuadsSetRotation(Rotation);
				IGraphics::CQuadItem Quad(At.x, At.y, W, H);
				Gr->QuadsDraw(&Quad, 1);
				Gr->QuadsEnd();
				Gr->QuadsSetRotation(0);
			};
			const auto SceneTexture = Texture(-1, {});
			if(!Lab && m_OtherChoice && m_OtherChoice->m_Kind == MAPART && SceneTexture.IsValid())
			{
				const float ImageScale = std::max(Size.x / m_OtherChoice->m_Width, Size.y / m_OtherChoice->m_Height);
				Draw(SceneTexture, Size * .5f, m_OtherChoice->m_Width * ImageScale, m_OtherChoice->m_Height * ImageScale, 0, ColorRGBA(1, 1, 1, .75f));
			}
			if(!Lab && m_Decor && !m_Arena)
			{
				Gr->TextureClear();
				Gr->QuadsBegin();
				for(int Layer = 0; Layer < 4; ++Layer)
				{
					Gr->SetColor(Accent.WithAlpha(.045f));
					Gr->DrawCircle(Pos.x, Pos.y, 24.f + Layer * 5.f, 24);
					if(CompareActive)
						Gr->DrawCircle(Pos.x - Size.x * .48f, Pos.y, 24.f + Layer * 5.f, 24);
				}
				Gr->QuadsEnd();
			}

			if(!Lab && m_Arena)
				Draw({}, vec2(Size.x / 2, Floor + 10), Size.x, 20, 0, ColorRGBA(.36f, .32f, .42f, 1));
			if(Lab && !m_Lab.m_Background)
			{
				const bool HasPreview = pEnvironment && !m_ShowCurrent && m_Lab.m_TileAtlas.IsValid() && LabAtlas(*pEnvironment) != ELabAtlas::UNVERIFIED;
				const auto Active = G->m_MapImages.GetEntities(MAP_IMAGE_ENTITY_LAYER_TYPE_ALL_EXCEPT_SWITCH);
				if(CompareEnvironment && HasPreview)
				{
					G->Ui()->ClipEnable(&Left);
					m_Lab.DrawMap(G, Scene, Size, Floor, Active, ELabAtlas::ENTITIES);
					G->Ui()->ClipDisable();
					G->Ui()->ClipEnable(&Right);
				}
				m_Lab.DrawMap(G, Scene, Size, Floor, HasPreview ? m_Lab.m_TileAtlas : Active, HasPreview ? LabAtlas(*pEnvironment) : ELabAtlas::ENTITIES);
				if(CompareEnvironment && HasPreview)
					G->Ui()->ClipDisable();
			}
			if(Lab && !m_Lab.m_ShowTee)
			{
				Gr->TextureClear();
				Gr->MapScreen(Previous);
				G->Ui()->ClipDisable();
				return;
			}

			if(m_Attack < .46f)
			{
				const float Fade = 1 - m_Attack / .46f;
				const auto &Skin = G->m_GameSkin;
				if(m_ShotWeapon == WEAPON_LASER)
					Draw({}, m_ShotOrigin + m_ShotAim * 75, 150, 4, angle(m_ShotAim), ColorRGBA(.72f, .60f, 1, Fade));
				else if(m_ShotWeapon == WEAPON_HAMMER || m_ShotWeapon == WEAPON_NINJA)
					Draw(Texture(SPRITE_PART_HIT01, G->m_ParticlesSkin.m_SpriteParticleHit), m_ShotOrigin, 30, 30, angle(m_ShotAim), ColorRGBA(1, 1, 1, Fade));
				else
				{
					const auto *pSprite = g_pData->m_Weapons.m_aId[m_ShotWeapon].m_pSpriteProj;
					auto Tex = Texture(int(pSprite - g_pData->m_aSprites), Skin.m_aSpriteWeaponProjectiles[m_ShotWeapon]);
					const auto Shot = m_ShotOrigin + m_ShotAim * m_Attack * 260.f + vec2(0, m_ShotWeapon == WEAPON_GRENADE ? m_Attack * m_Attack * 180.f : 0);
					Draw(Tex, Shot, 26, 14, angle(m_ShotAim));
					Draw(m_ShotWeapon == WEAPON_GRENADE ? Texture(SPRITE_PART_SMOKE, G->m_ParticlesSkin.m_SpriteParticleSmoke) : Texture(SPRITE_PART_BALL, G->m_ParticlesSkin.m_SpriteParticleBall), Shot - m_ShotAim * 14, 16, 16, m_Attack * 7, ColorRGBA(1, 1, 1, Fade * .6f));
				}
			}
			if(Jump)
				m_AirEffect = 0;
			if(m_AirEffect < .28f)
				Draw(Texture(SPRITE_PART_AIRJUMP, G->m_ParticlesSkin.m_SpriteParticleAirJump), Pos + vec2(0, 20 + m_AirEffect * 75), 28, 28, 0, ColorRGBA(1, 1, 1, 1 - m_AirEffect / .28f));
			if(CompareActive)
			{
				const vec2 Offset(-Size.x * .48f, 0);
				G->m_Players.RenderStudio(Scene, OriginalInfo, Pos + Offset, m_Aim, m_Weapon, Emote, m_Attack, false, 0, true, Hook + Offset,
					[](int, IGraphics::CTextureHandle Current) { return Current; });
			}
			G->m_Players.RenderStudio(Scene, Info, Pos, m_Aim, m_Weapon, Emote, m_Attack, (m_Y < -.1f || m_Mode == 2 || m_Mode == 5), Move, m_Jumps < 2, Hook, Texture);
			if(Live && G->m_aClients[ClientId].m_Predicted.m_Invincible)
			{
				const float Phase = std::chrono::duration<float>(time_get_nanoseconds() % std::chrono::seconds(3)).count() * 2 * pi / 3;
				Draw(G->m_ExtrasSkin.m_SpriteParticleSparkle, Pos + direction(Phase) * 28, 13, 13, Phase);
			}
			if(m_OtherChoice && m_OtherChoice->m_Kind == EMOTES && !m_ShowCurrent)
			{
				const int Emotion = int(time_get() / time_freq()) % 16;
				Draw(Texture(SPRITE_OOP + Emotion, G->m_EmoticonsSkin.m_aSpriteEmoticons[Emotion]), Pos - vec2(0, 55), 35, 35, 0);
			}
			if(Hover && m_OtherChoice && m_OtherChoice->m_Kind == CURSOR && SceneTexture.IsValid())
			{
				const vec2 Pointer = (G->Ui()->MousePos() - vec2(Area.x, Area.y)) / Scale;
				Draw(SceneTexture, Pointer + vec2(12, 12), 24, 24, 0);
			}
			Gr->TextureClear();
			Gr->MapScreen(Previous);
			G->Ui()->ClipDisable();
			if(m_Mode == 3 && m_Attack > .75f)
				m_Attack = -1;
			else
				m_Attack = std::min(m_Attack + Dt, 10.f);
			if(m_Mode == 4 && m_HookTime > 1.1f)
				m_HookTime = -1;
			else
				m_HookTime = std::min(m_HookTime + Dt, 10.f);
			m_AirEffect = std::min(m_AirEffect + Dt, 10.f);
		}

		float m_AirEffect = 10.f;
	};
	CStudio Studio;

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
	void Navigate(CGameClient *G, int View, int Kind)
	{
		Market.m_Previous.clear();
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
		if(View == 1 || View == 2 || View == 4)
			Market.Scan(G);
		Market.m_Kind = Kind;
		Market.m_Page = 1;
		Market.m_LocalPage = 0;
		if(!View)
			Market.Page(G, true);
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
			ToggleFavorite(G, A);
		const bool Active = Market.Active(A);
		if(Button(G, s_Install[Index], Actions, Active ? Localize("In use") : Installed ? Localize("Apply") :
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
		if(!Detail && G->Ui()->DoButtonLogic(&s_Open[Index], 0, &R, BUTTONFLAG_LEFT))
			Market.OpenDetail(G, A);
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
	if(Studio.m_Open && Market.m_WasVisible && !Market.m_Rendered)
		Studio.Close(G);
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
	Market.m_WasVisible = Market.m_Rendered;
	Market.m_Rendered = false;
	ContinuePreset(G);
}
void EroMarketShutdown(CGameClient *G)
{
	Studio.Close(G);
	if(Market.m_Scan)
		Market.m_Scan->Abort();
	if(Market.m_CacheScan)
		Market.m_CacheScan->Abort();
	for(auto &R : {Market.m_Catalog, Market.m_Download, Market.m_Preview})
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
void EroStudioOpen(CGameClient *G)
{
	Studio.Open(G, nullptr);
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
		Market.m_View = EroMemory::Index(EroMemory::MARKET_VIEW, 4);
		Market.m_Kind = EroMemory::Index(EroMemory::MARKET_KIND, NUM_KINDS - 1);
		Market.m_LocalPage = EroMemory::Index(EroMemory::MARKET_LOCAL, 10000);
		Market.m_Page = 1 + EroMemory::Index(EroMemory::MARKET_PAGE, 9999);
		Market.m_Category = EroMemory::Index(EroMemory::MARKET_FILTER, NUM_KINDS) - 1;
		Market.m_Source = EroMemory::Index(EroMemory::MARKET_SOURCE, Market.m_View == 2 ? 2 : 3);
		Market.m_Order = EroMemory::Index(EroMemory::MARKET_ORDER, 3);
		Market.m_Popular = EroMemory::Flag(47);
		if(Market.m_View == 1 || Market.m_View == 2 || Market.m_View == 4)
			Market.Scan(G);
	}
	EroMemory::CScope Memory(56 + Market.m_View);
	const auto MenuPalette = EroBrowserStyle::Palette();
	Market.m_Rendered = true;
	if(Studio.m_Open)
	{
		View.Draw(MenuPalette.m_Back, IGraphics::CORNER_ALL, 8);
		View.Margin(10, &View);
		if(Market.Busy())
		{
			CUIRect Download;
			View.HSplitBottom(26, &View, &Download);
			DownloadBar(G, Download);
		}
		Studio.Render(G, View);
		if(Studio.m_Open)
		{
			EroMemory::Values[EroMemory::STUDIO_KIND] = Studio.m_BrowseKind + 1;
			EroMemory::Values[EroMemory::STUDIO_ZOOM] = Studio.m_Zoom;
			EroMemory::Values[EroMemory::STUDIO_MODE] = Studio.m_Mode;
			EroMemory::Set(54, Studio.m_Settings);
			EroMemory::Set(55, Studio.m_InstalledOnly);
			EroMemory::Set(56, Studio.m_HookMode);
		}
		return;
	}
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
	if(s_Size < 0)
	{
		const auto Choice = Read(G->Storage(), "ero-market/grid", 2);
		s_Size = Choice.size() == 2 && Choice[0] >= '0' && Choice[0] <= '2' ? Choice[0] - '0' : 1;
		s_Auto = Choice.size() != 2 || Choice[1] != '0';
	}
	auto SaveGrid = [&]() { Store(G->Storage(), "ero-market/grid", std::to_string(s_Size) + (s_Auto ? "1" : "0")); };
	static CButtonContainer s_SizeId, s_Mode;
	CUIRect Size, Mode, StudioButton;
	Head.VSplitRight(100, &Head, &StudioButton);
	static CButtonContainer s_Studio;
	if(Button(G, s_Studio, StudioButton, "Ero Studio 2.0"))
	{
		Studio.Open(G, nullptr);
		return;
	}
	Head.VSplitRight(83, &Head, &Mode);
	Head.VSplitRight(88, &Head, &Size);
	if(Button(G, s_SizeId, Size, Localize(s_Size == 0 ? "Compact" : s_Size == 1 ? "Medium" :
										      "Large")))
	{
		s_Size = (s_Size + 1) % 3;
		SaveGrid();
	}
	if(Button(G, s_Mode, Mode, Localize(s_Auto ? "Scroll" : "Pages")))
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
	static CButtonContainer s_Categories[NUM_KINDS], s_Sections[4];
	for(int I = 0; I < NUM_KINDS; ++I)
	{
		Side.HSplitTop(27, &Bar, &Side);
		if(Button(G, s_Categories[I], Bar, Localize(CATEGORIES[I].m_pLabel), Market.m_View == 0 && Market.m_Kind == I, apIcons[I]))
		{
			Navigate(G, 0, I);
		}
	}
	Side.HSplitTop(12, nullptr, &Side);
	const char *Labels[] = {"Library", "Favorites", "Downloads", "Collections"};
	for(int I = 0; I < 4; ++I)
	{
		Side.HSplitTop(27, &Bar, &Side);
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
			if(It != Market.m_Library.end() && !Market.Busy())
			{
				CUIRect Retry;
				Bar.VSplitRight(95, &Bar, &Retry);
				const bool Installed = Market.m_Installed.count(It->first);
				if(Button(G, s_Retry[I], Retry, Localize(Installed ? "Try in Studio" : "Retry")))
				{
					if(Installed)
						Studio.Open(G, &It->second);
					else
						Market.Install(G, It->second);
				}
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
		static std::chrono::nanoseconds SearchAt{};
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
			{
				CUIRect Try;
				View.HSplitBottom(23, &View, &Try);
				static CButtonContainer s_Try;
				if(Button(G, s_Try, Try, Localize(It->m_Local || Market.m_Installed.count(It->Key()) ? "Edit in Studio" : "Try in Ero Studio")))
				{
					Studio.Open(G, &*It);
					if(It->m_Local || Market.m_Installed.count(It->Key()))
						Studio.m_Work.m_Tab = 1;
					return;
				}
			}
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
		if(!Market.m_Catalog && Market.m_Query.empty() && !Market.m_Scan)
			Text(G, View, Localize(Market.m_View == 1 ? "No matching resources" : Market.m_View == 2 ? "No favorites yet" :
														    "No matching resources"),
				14, TEXTALIGN_MC);
		return;
	}
	static CScrollRegion s_GridScroll;
	auto Params = EroBrowserStyle::ScrollStyle();
	Params.m_ScrollUnit = 40;
	Params.m_ScrollbarThickness = 8;
	Params.m_ScrollbarMargin = 1;
	CUIRect GridArea = View;
	static int LastPage = -1;
	if(LastPage != Page)
	{
		if(!Market.m_KeepScroll)
			s_GridScroll.Reset();
		LastPage = Page;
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
		if(Market.m_Queue.size() < PAGE_SIZE && !Market.m_Textures.count(A.Key()) && Market.m_TriedLocal.insert(A.Key()).second)
			Market.m_Queue.push_back(A);
		Card(G, A, R, I, false);
	}
	s_GridScroll.End();
	for(auto It = Market.m_Textures.begin(); It != Market.m_Textures.end();)
	{
		if(!Visible.count(It->first))
		{
			G->Graphics()->UnloadTexture(&It->second);
			Market.m_TriedLocal.erase(It->first);
			It = Market.m_Textures.erase(It);
		}
		else
			++It;
	}
	Market.m_Queue.erase(std::remove_if(Market.m_Queue.begin(), Market.m_Queue.end(), [&](const CAsset &A) {if(Visible.count(A.Key()))return false;Market.m_TriedLocal.erase(A.Key());return true; }), Market.m_Queue.end());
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
		std::string m_Background, m_Art, m_Title, m_Layout;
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
		if(!P.m_Layout.empty())
		{
			W.WriteAttribute("layoutV1");
			W.WriteStrValue(P.m_Layout.c_str());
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
		P.m_Layout = EroLayout::Serialize(EroLayout::Parse(g_Config.m_EroLayout0));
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
			P.m_Layout = Field(*J, "layoutV1");
			if(P.m_Layout != EroLayout::Serialize(EroLayout::Parse(P.m_Layout.c_str())))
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
	if(!P.m_Layout.empty())
	{
		str_copy(g_Config.m_EroLayout0, P.m_Layout.c_str());
		Studio.m_Work.m_Loaded = false;
	}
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
	if(A.m_Local || Studio.m_Open || Market.Busy() || PendingPreset || Market.m_Scan || !Market.m_Installed.count(A.Key()))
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
