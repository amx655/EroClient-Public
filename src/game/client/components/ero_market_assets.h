#ifndef GAME_CLIENT_COMPONENTS_ERO_MARKET_ASSETS_H
#define GAME_CLIENT_COMPONENTS_ERO_MARKET_ASSETS_H
#include <engine/gfx/image_loader.h>
#include <engine/http.h>
#include <engine/shared/jobs.h>
#include <engine/shared/json.h>

#include <string>
#include <vector>
#include <set>
namespace EroMarketAssets
{
	constexpr int PAGE_SIZE = 18;
	constexpr unsigned MAX_FILE = 8 * 1024 * 1024;
	constexpr int MAX_SIDE = 2048;
	enum EKind
	{
		GAME,
		SKIN,
		ENTITIES,
		PARTICLES,
		EMOTES,
		CURSOR,
		MAPART,
		NUM_KINDS
	};
	struct CCategory
	{
		const char *m_pApi, *m_pRemote, *m_pDir, *m_pLabel;
		int m_Cols, m_Rows;
	};
	constexpr CCategory CATEGORIES[] = {
		{"gameskin", "gameskins", "assets/game", "Game", 32, 16}, {"skin", "skins", "skins", "Skins", 8, 4},
		{"entity", "entities", "assets/entities", "Entities", 16, 16}, {"particle", "particles", "assets/particles", "Particles", 8, 8},
		{"emoticon", "emoticons", "assets/emoticons", "Emoticons", 4, 4}, {"cursor", "cursors", "ero-market/cursors", "Cursors", 1, 1}, {"mapres", "mapres", "mapres", "Map art", 1, 1}};

	using Json = std::unique_ptr<json_value, decltype(&json_value_free)>;
	struct CSpritePaint
	{
		int m_Hue = -1, m_Opacity = 100, m_Light = 100, m_Saturation = 100;
		bool Original() const { return m_Hue < 0 && m_Opacity == 100 && m_Light == 100 && m_Saturation == 100; }
		std::string Key() const
		{
			return Original() ? "" : "_" + std::to_string(m_Hue) + "_" + std::to_string(m_Opacity) + "_" +
				std::to_string(m_Light) + "_" + std::to_string(m_Saturation);
		}
		void Apply(CImageInfo &Image, int X, int Y, int Width, int Height) const;
	};

	struct CAsset
	{
		int m_Kind = 0, m_Id = 0, m_Size = 0, m_Width = 0, m_Height = 0;
		std::string m_Name, m_Author, m_Hash, m_File, m_Thumb, m_Tags;
		std::string m_MixPath; // Runtime-only local atlas path, never read from remote metadata.
		int m_GridX = 0, m_GridY = 0;
		int m_CropX = 0, m_CropY = 0, m_CropW = 0, m_CropH = 0, m_SpriteId = -1;
		CSpritePaint m_Paint;
		bool m_Local = false;
		std::string Key() const { return !m_MixPath.empty() ? "mixview_" + m_Hash + "_" + std::to_string(m_Id) + "_" + std::to_string(m_SpriteId) + m_Paint.Key() : m_Local ? "local_" + m_Hash : std::to_string(m_Kind) + "_" + std::to_string(m_Id); }
		std::string LocalName() const { return m_Local ? m_Name : "ero_" + m_Hash.substr(0, 18); }
		std::string Path() const { return std::string(CATEGORIES[m_Kind].m_pDir) + "/" + LocalName() + ".png"; }
	};

	bool SafeRemote(const std::string &Path, int Kind);
	bool CacheName(const std::string &Name);
	bool PngHeader(const uint8_t *pHeader, size_t Length, int Kind, int &Width, int &Height);
	bool Compatible(int Kind, unsigned Width, unsigned Height);
	bool Matches(const CAsset &Asset, const char *pQuery);
	std::string ReadAsset(IStorage *pStorage, const CAsset &Asset);

	class CLibraryScan final : public IJob
	{
		IStorage *m_pStorage;
		void Run() override;

	public:
		explicit CLibraryScan(IStorage *pStorage) : m_pStorage(pStorage) { Abortable(true); }
		std::vector<CAsset> m_Assets;
		std::set<std::string> m_Stars;
	};

	class CCacheScan final : public IJob
	{
		IStorage *m_pStorage;
		void Run() override;

	public:
		struct CEntry
		{
			std::string m_Path;
			int64_t m_Size, m_Time;
		};
		explicit CCacheScan(IStorage *pStorage) : m_pStorage(pStorage) { Abortable(true); }
		std::vector<CEntry> m_Files;
		bool m_Overflow = false;
	};

	std::string Field(const json_value &V, const char *pName);
	int Number(const json_value &V, const char *pName);
	std::string Digest(const void *p, size_t Size);
	bool ParseAsset(const json_value &V, int Kind, CAsset &A);
	std::string Serialize(const CAsset &A);
	std::string Read(IStorage *p, const std::string &Path, unsigned Limit);
	bool Store(IStorage *p, const std::string &Path, const std::string &S);
	bool Decode(const std::string &Bytes, CImageInfo &Img, const CAsset *A);
	class CAssetValidation final : public IJob
	{
		CAsset m_Asset;
		bool m_Card;
		IStorage *m_pStorage = nullptr;
		bool m_Thumbnail = false;
		void Run() override;

	public:
		CAssetValidation(const CAsset &Asset, std::string Bytes, bool Card = false, IStorage *pStorage = nullptr, bool Thumbnail = false) : m_Asset(Asset), m_Card(Card), m_pStorage(pStorage), m_Thumbnail(Thumbnail), m_Bytes(std::move(Bytes)) { Abortable(true); }
		std::string m_Bytes;
		CImageInfo m_Image;
		bool m_Valid = false;
		bool m_Pixel = false;
	};

	struct CTeeDataProvider
	{
		static std::string Page(int Kind, int Page, const char *pQuery, bool Popular);
		static std::shared_ptr<IHttpRequest> Fetch(IHttp *Http, const std::string &Url, int Limit);
	};
}
#endif
