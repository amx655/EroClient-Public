#include "ero_market_assets.h"

#include <base/hash.h>
#include <base/io.h>
#include <base/mem.h>
#include <base/str.h>

#include <engine/gfx/image_manipulation.h>
#include <engine/gfx/sprite_quality.h>
#include <engine/shared/jsonwriter.h>
#include <engine/storage.h>

#include <algorithm>
#include <base/color.h>
namespace EroMarketAssets
{
	void CSpritePaint::Apply(CImageInfo &Image, int X, int Y, int Width, int Height) const
	{
		if(Original() || Image.m_Format != CImageInfo::FORMAT_RGBA || X < 0 || Y < 0 || Width <= 0 || Height <= 0 ||
			X + Width > int(Image.m_Width) || Y + Height > int(Image.m_Height))
			return;
		const auto Color = color_cast<ColorRGBA>(ColorHSLA(std::max(0, m_Hue) / 360.f, .82f, .55f));
		const float aTint[] = {Color.r, Color.g, Color.b};
		for(int y = Y; y < Y + Height; ++y)
		{
			auto *p = Image.m_pData + 4 * (y * Image.m_Width + X);
			for(int x = 0; x < Width; ++x, p += 4)
			{
				const float Gray = (.2126f * p[0] + .7152f * p[1] + .0722f * p[2]);
				for(int k = 0; k < 3; ++k)
				{
					const float Base = m_Hue < 0 ? float(p[k]) : aTint[k] * Gray;
					const float Adjusted = Gray + (Base - Gray) * (m_Saturation * .01f);
					p[k] = static_cast<unsigned char>(std::clamp(Adjusted * (m_Light * .01f) + .5f, 0.f, 255.f));
				}
				p[3] = (p[3] * m_Opacity + 50) / 100;
			}
		}
	}

	std::string Field(const json_value &V, const char *pName)
	{
		const auto &F = V[pName];
		return F.type == json_string && F.u.string.length == unsigned(str_length((const char *)F)) ? (const char *)F : "";
	}
	int Number(const json_value &V, const char *pName)
	{
		const auto &F = V[pName];
		return F.type == json_integer && F.u.integer >= 0 && F.u.integer <= INT32_MAX ? (int)F.u.integer : -1;
	}

	bool Plain(const std::string &S, size_t Limit)
	{
		return !S.empty() && str_utf8_check(S.c_str()) && S.size() <= Limit && std::none_of(S.begin(), S.end(), [](unsigned char C) { return C < 32 || C == 127; });
	}
	std::string Digest(const void *p, size_t Size)
	{
		char aHash[MD5_MAXSTRSIZE];
		md5_str(md5(p, Size), aHash, sizeof(aHash));
		return aHash;
	}

	bool SafeRemote(const std::string &Path, int Kind)
	{
		if(Kind < 0 || Kind >= NUM_KINDS)
			return false;
		std::string Prefix = "/" + std::string(CATEGORIES[Kind].m_pRemote) + "/";
		if(Path.rfind(Prefix, 0) != 0 || Path.size() > 175 || Path.size() < 5 || Path.substr(Path.size() - 4) != ".png" || Path.find("..") != std::string::npos)
			return false;
		return std::all_of(Path.begin(), Path.end(), [](unsigned char C) { return (C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z') || (C >= '0' && C <= '9') || C == '_' || C == '-' || C == '/' || C == '.'; });
	}
	bool ParseAsset(const json_value &V, int Kind, CAsset &A)
	{
		if(Kind < 0 || Kind >= NUM_KINDS || Field(V, "status") != "accepted")
			return false;
		A.m_Kind = Kind;
		A.m_Id = Number(V, "id");
		A.m_Size = Number(V, "size");
		A.m_Width = Number(V, "width");
		A.m_Height = Number(V, "height");
		A.m_Name = Field(V, "name");
		A.m_Author = Field(V["author"], "name");
		A.m_Tags = Field(V, "tags");
		if(!Plain(A.m_Tags, 256))
			A.m_Tags.clear();
		const auto &Tags = V["tags"];
		if(Tags.type == json_array)
		{
			for(unsigned i = 0; i < std::min(16u, Tags.u.array.length); ++i)
			{
				const auto &Tag = Tags[i];
				const std::string Name = Tag.type == json_string ? std::string(Tag.u.string.ptr, Tag.u.string.length) : Field(Tag, "name");
				if(Plain(Name, 48) && A.m_Tags.size() + Name.size() < 256)
					A.m_Tags += " " + Name;
			}
		}
		A.m_Hash = Field(V, "checksum");
		A.m_File = Field(V, "file_path");
		A.m_Thumb = Field(V, "thumbnail_path");
		if(!SafeRemote(A.m_Thumb, Kind))
			A.m_Thumb.clear();
		MD5_DIGEST Hash;
		return A.m_Id > 0 && A.m_Size > 0 && A.m_Size <= int(MAX_FILE) && Plain(A.m_Name, 100) && (A.m_Author.empty() || Plain(A.m_Author, 127)) &&
		       A.m_Hash.size() == 32 && md5_from_str(&Hash, A.m_Hash.c_str()) == 0 && SafeRemote(A.m_File, Kind) &&
		       Compatible(Kind, A.m_Width, A.m_Height);
	}
	std::string Serialize(const CAsset &A)
	{
		CJsonStringWriter W;
		W.BeginObject();
		auto Str = [&](const char *K, const std::string &V) {W.WriteAttribute(K);W.WriteStrValue(V.c_str()); };
		auto Int = [&](const char *K, int V) {W.WriteAttribute(K);W.WriteIntValue(V); };
		Int("kind", A.m_Kind);
		Int("id", A.m_Id);
		Int("size", A.m_Size);
		Int("width", A.m_Width);
		Int("height", A.m_Height);
		Str("name", A.m_Name);
		if(!A.m_Tags.empty())
			Str("tags", A.m_Tags);
		Str("status", "accepted");
		Str("checksum", A.m_Hash);
		Str("file_path", A.m_File);
		Str("thumbnail_path", A.m_Thumb);
		W.WriteAttribute("author");
		W.BeginObject();
		Str("name", A.m_Author);
		W.EndObject();
		W.EndObject();
		return W.GetOutputString();
	}

	static std::string ReadFrom(IStorage *p, const std::string &Path, unsigned Limit, int Type)
	{
		auto F = p->OpenFile(Path.c_str(), IOFLAG_READ, Type);
		if(!F)
			return {};
		auto N = io_length(F);
		std::string S;
		if(N > 0 && N <= Limit)
		{
			S.resize(N);
			if(io_read(F, S.data(), N) != N)
				S.clear();
		}
		io_close(F);
		return S;
	}
	std::string Read(IStorage *p, const std::string &Path, unsigned Limit)
	{
		return ReadFrom(p, Path, Limit, IStorage::TYPE_SAVE);
	}

	std::string ReadAsset(IStorage *pStorage, const CAsset &Asset)
	{
		return ReadFrom(pStorage, Asset.Path(), MAX_FILE, Asset.m_Local ? IStorage::TYPE_ALL : IStorage::TYPE_SAVE);
	}

	bool Store(IStorage *p, const std::string &Path, const std::string &S)
	{
		const std::string Tmp = Path + ".part";
		if(p->FileExists(Tmp.c_str(), IStorage::TYPE_SAVE))
			return false;
		auto F = p->OpenFile(Tmp.c_str(), IOFLAG_WRITE, IStorage::TYPE_SAVE);
		if(!F)
			return false;
		const bool Written = io_write(F, S.data(), S.size()) == S.size();
		const bool Closed = io_close(F) == 0;
		if(Written && Closed && p->RenameFile(Tmp.c_str(), Path.c_str(), IStorage::TYPE_SAVE))
			return true;
		p->RemoveFile(Tmp.c_str(), IStorage::TYPE_SAVE);
		return false;
	}
	bool CacheName(const std::string &Name)
	{
		const bool Image = Name.size() == 41 && (Name.starts_with("orig-") || Name.starts_with("card-")) && Name.ends_with(".png");
		if(!Image && !(Name.size() == 37 && Name.ends_with(".json")))
			return false;
		const size_t Start = Image ? 5 : 0;
		return Name.find_first_not_of("0123456789abcdefABCDEF", Start) == Start + 32;
	}

	bool Compatible(int Kind, unsigned Width, unsigned Height)
	{
		return Kind >= 0 && Kind < NUM_KINDS && Width && Height && Width <= MAX_SIDE && Height <= MAX_SIDE &&
			Width % CATEGORIES[Kind].m_Cols == 0 && Height % CATEGORIES[Kind].m_Rows == 0;
	}

	bool Matches(const CAsset &Asset, const char *pQuery)
	{
		return !*pQuery || str_utf8_find_nocase(Asset.m_Name.c_str(), pQuery) || str_utf8_find_nocase(Asset.m_Author.c_str(), pQuery);
	}

	static unsigned Dim(const uint8_t *pBytes)
	{
		return uint32_t(pBytes[0]) << 24 | uint32_t(pBytes[1]) << 16 | uint32_t(pBytes[2]) << 8 | pBytes[3];
	}

	bool PngHeader(const uint8_t *pHeader, size_t Length, int Kind, int &Width, int &Height)
	{
		if(Length < 33 || Length > MAX_FILE || mem_comp(pHeader, "\x89PNG\r\n\x1a\n", 8) ||
			Dim(pHeader + 8) != 13 || mem_comp(pHeader + 12, "IHDR", 4))
			return false;
		const unsigned W = Dim(pHeader + 16), H = Dim(pHeader + 20);
		if(!Compatible(Kind, W, H))
			return false;
		Width = int(W);
		Height = int(H);
		return true;
	}

	void CLibraryScan::Run()
	{
		// Read just the header here. The regular PNG validator still runs before use.
		for(int Kind = 0; Kind < NUM_KINDS && State() != STATE_ABORTED; ++Kind)
		{
			struct CContext
			{
				CLibraryScan *m_pJob;
				int m_Kind;
				int m_Left;
			} Context{this, Kind, 1024};
			m_pStorage->ListDirectory(IStorage::TYPE_ALL, CATEGORIES[Kind].m_pDir, [](const char *pName, int Dir, int Type, void *pUser) {
				auto &Ctx = *static_cast<CContext *>(pUser);
				auto &Job = *Ctx.m_pJob;
				if(Job.State() == STATE_ABORTED || Job.m_Assets.size() >= 4096 || Ctx.m_Left <= 0)
					return 1;
				if(Dir || !str_endswith(pName, ".png") || !str_valid_filename(pName))
					return 0;
				if((Ctx.m_Kind == GAME || Ctx.m_Kind == PARTICLES || Ctx.m_Kind == SKIN) && str_startswith_nocase(pName, "mix_"))
					return 0;
				--Ctx.m_Left;
				CAsset A;
				A.m_Local = true;
				A.m_Kind = Ctx.m_Kind;
				A.m_Name.assign(pName, str_length(pName) - 4);
				if(!str_valid_filename(A.m_Name.c_str()) || A.m_Name.size() >= (A.m_Kind == SKIN ? 24u : 50u))
					return 0;
				const auto Path = A.Path();
				auto File = Job.m_pStorage->OpenFile(Path.c_str(), IOFLAG_READ, Type);
				if(!File)
					return 0;
				const auto Size = io_length(File);
				uint8_t aHeader[33];
				const bool Valid = Size >= 33 && Size <= MAX_FILE && io_read(File, aHeader, sizeof(aHeader)) == sizeof(aHeader);
				io_close(File);
				if(!Valid || !PngHeader(aHeader, Size, A.m_Kind, A.m_Width, A.m_Height))
					return 0;
				A.m_Size = int(Size);
				A.m_Hash = Digest(Path.data(), Path.size()); // Stable favourite key, never a remote checksum.
				if(Job.m_pStorage->FileExists(("ero-market/favorites/" + A.Key()).c_str(), IStorage::TYPE_SAVE))
					Job.m_Stars.insert(A.Key());
				Job.m_Assets.push_back(std::move(A));
				return 0;
			}, &Context);
		}
	}

	void CCacheScan::Run()
	{
		m_pStorage->ListDirectoryInfo(IStorage::TYPE_SAVE, "ero-market/cache", [](const CFsFileInfo *pInfo, int Dir, int, void *pUser) {
			auto &Job = *static_cast<CCacheScan *>(pUser);
			if(Dir || !CacheName(pInfo->m_pName))
				return 0;
			if(Job.m_Files.size() >= 4096 || Job.State() == STATE_ABORTED)
			{
				Job.m_Overflow = true;
				return 1;
			}
			const std::string Path = std::string("ero-market/cache/") + pInfo->m_pName;
			if(auto File = Job.m_pStorage->OpenFile(Path.c_str(), IOFLAG_READ, IStorage::TYPE_SAVE))
			{
				const auto Size = io_length(File);
				io_close(File);
				if(Size >= 0)
					Job.m_Files.push_back({Path, Size, int64_t(pInfo->m_TimeModified)});
			}
			return 0;
		}, this);
		std::sort(m_Files.begin(), m_Files.end(), [](const auto &A, const auto &B) { return A.m_Time < B.m_Time; });
	}

	bool Decode(const std::string &Bytes, CImageInfo &Img, const CAsset *A)
	{
		const auto *P = reinterpret_cast<const uint8_t *>(Bytes.data());
		int W, H;
		if(!PngHeader(P, Bytes.size(), A ? A->m_Kind : MAPART, W, H))
			return false;
		if(A && (W != A->m_Width || H != A->m_Height || Bytes.size() != unsigned(A->m_Size) || (!A->m_Local && Digest(P, Bytes.size()) != A->m_Hash)))
			return false;
		CByteBufferReader Reader(P, Bytes.size());
		int Incompatible = 0;
		return CImageLoader::LoadPng(Reader, "Ero Market", Img, Incompatible) && (!A || Img.m_Format == CImageInfo::FORMAT_RGBA || (A->m_Kind == MAPART && Img.m_Format == CImageInfo::FORMAT_RGB));
	}

	void CAssetValidation::Run()
	{
		if(m_pStorage && m_Card && m_Asset.m_Local && !m_Asset.m_MixPath.empty())
		{
			m_Bytes = ReadFrom(m_pStorage, m_Asset.m_MixPath, MAX_FILE, IStorage::TYPE_ALL);
			m_Valid = Decode(m_Bytes, m_Image, nullptr) && m_Image.m_Format == CImageInfo::FORMAT_RGBA &&
				m_Asset.m_GridX > 0 && m_Asset.m_GridY > 0 &&
				m_Image.m_Width % m_Asset.m_GridX == 0 && m_Image.m_Height % m_Asset.m_GridY == 0;
			if(!m_Valid)
				return;
			const auto &A = m_Asset;
			if(A.m_CropX < 0 || A.m_CropY < 0 || A.m_CropW <= 0 || A.m_CropH <= 0 ||
				A.m_CropX + A.m_CropW > A.m_GridX || A.m_CropY + A.m_CropH > A.m_GridY)
			{
				m_Valid = false;
				return;
			}
			const int X = m_Image.m_Width / A.m_GridX, Y = m_Image.m_Height / A.m_GridY;
			CImageInfo Crop;
			Crop.m_Format = CImageInfo::FORMAT_RGBA;
			Crop.m_Width = A.m_CropW * X;
			Crop.m_Height = A.m_CropH * Y;
			Crop.Allocate();
			Crop.CopyRectFrom(m_Image, A.m_CropX * X, A.m_CropY * Y, Crop.m_Width, Crop.m_Height, 0, 0);
			m_Image.Free();
			m_Image = std::move(Crop);
			A.m_Paint.Apply(m_Image, 0, 0, m_Image.m_Width, m_Image.m_Height);
			const float Scale = 256.f / std::max(m_Image.m_Width, m_Image.m_Height);
			if(Scale < 1.f)
				SpriteQuality::Resize(m_Image, std::max(1, int(m_Image.m_Width * Scale)), std::max(1, int(m_Image.m_Height * Scale)), SpriteQuality::PixelArt(m_Image));
			m_Pixel = SpriteQuality::Prepare(m_Image);
			return;
		}
		else
		{
			// Only the gallery may use a derivative. Installation always validates the original.
			if(m_pStorage)
			{
				if(m_Card && !m_Asset.m_Local)
				{
					m_Bytes = Read(m_pStorage, "ero-market/cache/card-" + m_Asset.m_Hash + ".png", 1024 * 1024);
					m_Thumbnail = !m_Bytes.empty();
				}
				if(!m_Thumbnail)
				{
					m_Bytes = ReadAsset(m_pStorage, m_Asset);
					if(m_Bytes.empty() && !m_Asset.m_Local)
						m_Bytes = Read(m_pStorage, "ero-market/cache/orig-" + m_Asset.m_Hash + ".png", MAX_FILE);
				}
			}
			if(m_Card && m_Thumbnail)
			{
				int W, H;
				m_Valid = PngHeader(reinterpret_cast<const uint8_t *>(m_Bytes.data()), m_Bytes.size(), m_Asset.m_Kind, W, H) &&
					W <= 1024 && H <= 1024 && W * m_Asset.m_Height == H * m_Asset.m_Width &&
					Decode(m_Bytes, m_Image, nullptr) && (m_Image.m_Format == CImageInfo::FORMAT_RGBA || m_Asset.m_Kind == MAPART);
			}
			else
				m_Valid = Decode(m_Bytes, m_Image, &m_Asset);
		}
		if(m_Card && m_Valid && std::max(m_Image.m_Width, m_Image.m_Height) > 512)
		{
			float Scale = 512.f / std::max(m_Image.m_Width, m_Image.m_Height);
			ResizeImage(m_Image, std::max(2, int(m_Image.m_Width * Scale)), std::max(2, int(m_Image.m_Height * Scale)));
		}
	}
	std::string CTeeDataProvider::Page(int Kind, int Page, const char *pQuery, bool Popular)
	{
		char aQuery[193];
		EscapeUrl(aQuery, pQuery);
		return "https://teedata.net/api/" + std::string(CATEGORIES[Kind].m_pApi) + "/read?status=accepted&page=" + std::to_string(Page) + "&limit=" + std::to_string(PAGE_SIZE) + "&sort=" + (Popular ? "download" : "date") + (*aQuery ? "&name=" + std::string(aQuery) : "");
	}
	std::shared_ptr<IHttpRequest> CTeeDataProvider::Fetch(IHttp *Http, const std::string &Url, int Limit)
	{
		std::shared_ptr<IHttpRequest> R = HttpGet(Url.c_str());
		R->FollowRedirects(false);
		R->MaxResponseSize(Limit);
		R->Timeout({5000, 30000, 512, 8});
		R->LogProgress(HTTPLOG::FAILURE);
		Http->Run(R);
		return R;
	}

}
