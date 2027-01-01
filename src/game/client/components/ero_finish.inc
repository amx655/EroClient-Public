// Included once at the end of gameclient.cpp. Only worker-owned buffers here.
#include <engine/gfx/image_loader.h>
#include <engine/gfx/image_manipulation.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <sstream>
#include <iomanip>
#include <cstring>
#if defined(CONF_FAMILY_WINDOWS)
#include <base/windows.h>
#include <windows.h>
#endif
namespace EroFinish
{
	static bool ReadPng(IStorage *S, const std::string &Path, CImageInfo &Out, bool Saved = false)
	{
		auto F = S->OpenFile(Path.c_str(), IOFLAG_READ, Saved ? IStorage::TYPE_SAVE : IStorage::TYPE_ALL);
		if(!F)
			return false;
		int Flags = 0;
		bool Ok = CImageLoader::LoadPng(F, Path.c_str(), Out, Flags);
		return Ok && Out.m_Format == CImageInfo::FORMAT_RGBA && Out.m_Width && Out.m_Height;
	}
	static bool Paint(IStorage *S, const CResult &C, CImageInfo &Image)
	{
		Image.m_Width = 1200;
		Image.m_Height = 400;
		Image.m_Format = CImageInfo::FORMAT_RGBA;
		Image.Allocate();
		auto Pixel = [&](int X, int Y, int R, int G, int B, int A = 255) {
			if(X < 0 || Y < 0 || X >= 1200 || Y >= 400)
				return;
			auto P = Image.m_pData + 4 * (1200 * Y + X);
			if(A == 255)
			{
				P[0] = R;
				P[1] = G;
				P[2] = B;
			}
			else
			{
				P[0] = (P[0] * (255 - A) + R * A) / 255;
				P[1] = (P[1] * (255 - A) + G * A) / 255;
				P[2] = (P[2] * (255 - A) + B * A) / 255;
			}
			P[3] = 255;
		};
		const int Accent = C.m_Category == "Easy" ? 0x69dfbb : C.m_Category == "Main" ? 0xff98bd :
			C.m_Category == "Hard" ? 0xff916f : C.m_Category == "Insane" ? 0xc5a0ff :
			C.m_Category == "Extreme" ? 0xff647f : C.m_Category == "Mod" ? 0x85ceff : 0xe4adc9;
		auto Ink = [&](int X, int Y, int Rgb, int Opacity = 255) {
			Pixel(X, Y, Rgb >> 16, Rgb >> 8 & 255, Rgb & 255, Opacity);
		};
		for(int Y = 0; Y < 400; ++Y)
			for(int X = 0; X < 1200; ++X)
			{
				const int D = (X - 179) * (X - 179) + (Y - 200) * (Y - 200);
				Ink(X, Y, X < 8 ? Accent : 0x191722);
				if(D < 145 * 145)
					Ink(X, Y, Accent, D > 143 * 143 ? 80 : 23);
				if(Y == 296 && X >= 358 && X < 1156)
					Ink(X, Y, Accent, 75);
			}
		auto Sprite = [&](const CImageInfo &A, int X, int Y, int W, int H, int U, int V, int UW, int VH, bool Flip = false, int Packed = -1) {
			const ColorRGBA Tint = Packed < 0 ? ColorRGBA(1, 1, 1, 1) : color_cast<ColorRGBA>(ColorHSLA(Packed).UnclampLighting(ColorHSLA::DARKEST_LGT));
			for(int j = 0; j < H; j++)
				for(int i = 0; i < W; i++)
				{
					// Clamp sampling to this sprite. Interpolate premultiplied colour at transparent edges.
					const int X0 = U * A.m_Width / 8, X1 = (U + UW) * A.m_Width / 8 - 1;
					const int Y0 = V * A.m_Height / 4, Y1 = (V + VH) * A.m_Height / 4 - 1;
					const float Fx = X0 + ((Flip ? W - 1 - i : i) + .5f) * (X1 - X0 + 1) / W - .5f;
					const float Fy = Y0 + (j + .5f) * (Y1 - Y0 + 1) / H - .5f;
					const int L = int(std::floor(Fx)), T = int(std::floor(Fy));
					float Sum[4]{};
					for(int K = 0; K < 4; ++K)
					{
						const int Sx = L + (K & 1), Sy = T + (K >> 1);
						const auto Src = A.m_pData + 4 * (std::clamp(Sy, Y0, Y1) * A.m_Width + std::clamp(Sx, X0, X1));
						const float Weight = (1 - std::abs(Fx - Sx)) * (1 - std::abs(Fy - Sy)) * Src[3];
						Sum[3] += Weight;
						for(int Channel = 0; Channel < 3; ++Channel)
							Sum[Channel] += Weight * Src[Channel];
					}
					if(Sum[3] < .5f)
						continue;
					int P[4]{};
					for(int Channel = 0; Channel < 3; ++Channel)
						P[Channel] = int(Sum[Channel] / Sum[3] + .5f);
					P[3] = int(Sum[3] + .5f);
					if(Packed < 0)
						Pixel(X + i, Y + j, P[0], P[1], P[2], P[3]);
					else
					{
						const float Light = std::min(255.f, (P[0] + P[1] + P[2]) * (1.25f / 3.f));
						Pixel(X + i, Y + j, int(Light * Tint.r), int(Light * Tint.g), int(Light * Tint.b), P[3]);
					}
				}
		};
		CImageInfo Skin, Logo;
		bool Found = false;
		if(C.m_Skin[0] && str_valid_filename(C.m_Skin))
			for(auto Folder : {"skins/", "downloadedskins/"})
			{
				CImageInfo A;
				if(ReadPng(S, std::string(Folder) + C.m_Skin + ".png", A) && A.m_Width >= 8 && A.m_Width % 8 == 0 && A.m_Width == 2 * A.m_Height)
				{
					Skin = std::move(A);
					Found = true;
					break;
				}
			}
		if(!Found && !ReadPng(S, "skins/default.png", Skin))
			return false;
		// DDNet 0.6 atlas, idle pose. Outline pass precedes all fills.
		for(int Pass = 0; Pass < 2; ++Pass)
		{
			Sprite(Skin, 64, 227, 132, 66, 6, 2 - Pass, 2, 1, false, Pass ? C.m_Feet : -1);
			Sprite(Skin, 68, 72, 220, 220, Pass ? 0 : 3, 0, 3, 3, false, Pass ? C.m_Body : -1);
			if(Pass)
			{
				Sprite(Skin, 147, 127, 88, 88, 2, 3, 1, 1);
				Sprite(Skin, 176, 127, 88, 88, 2, 3, 1, 1, true);
			}
			Sprite(Skin, 162, 227, 132, 66, 6, 2 - Pass, 2, 1, false, Pass ? C.m_Feet : -1);
		}
		if(ReadPng(S, "ero_flow.png", Logo))
			Sprite(Logo, 976, 36, 44, 44, 0, 0, 8, 4);
		void *Bytes = nullptr;
		unsigned Len = 0;
		if(!S->ReadFile("fonts/DejaVuSans.ttf", IStorage::TYPE_ALL, &Bytes, &Len))
			return false;
		FT_Library Lib = nullptr;
		FT_Face Face = nullptr;
		bool Ok = !FT_Init_FreeType(&Lib) && !FT_New_Memory_Face(Lib, (FT_Byte *)Bytes, Len, 0, &Face);
		if(Ok)
		{
			auto Text = [&](const char *P, int X, int Y, int Size, int Rgb = 0xf7f3fa, int End = 1156) {
				for(; Size > 17; Size -= 2)
				{
					FT_Set_Pixel_Sizes(Face, 0, Size);
					int Width = 0;
					for(auto Q = P; *Q;)
						if(!FT_Load_Char(Face, str_utf8_decode(&Q), FT_LOAD_DEFAULT))
							Width += Face->glyph->advance.x >> 6;
					if(X + Width <= End)
						break;
				}
				FT_Set_Pixel_Sizes(Face, 0, Size);
				while(*P)
				{
					int Ch = str_utf8_decode(&P);
					if(Ch < 0 || FT_Load_Char(Face, Ch, FT_LOAD_RENDER))
						continue;
					auto G = Face->glyph;
					auto &B = G->bitmap;
					if(X + int(B.width) + G->bitmap_left > End)
						break;
					for(int j = 0; j < int(B.rows); j++)
						for(int i = 0; i < int(B.width); i++)
							Ink(X + i + G->bitmap_left, Y + j - G->bitmap_top, Rgb, B.buffer[j * B.pitch + i]);
					X += G->advance.x >> 6;
				}
			};
			Text("EroClient", 1026, 68, 27);
			Text(C.m_Name, 358, 70, 35, Accent, 950);
			Text(C.m_Map, 355, 147, 60);
			char Clock[48];
			str_format(Clock, sizeof(Clock), "%02d:%02d:%02d.%03d", C.m_Time / 3600000, C.m_Time / 60000 % 60, C.m_Time / 1000 % 60, C.m_Time % 1000);
			Text(Clock, 352, 251, 80, Accent, 926);
			if(C.m_Points >= 0)
				Text(("+" + std::to_string(C.m_Points) + " PTS").c_str(), 940, 241, 34, Accent);
			else if(!C.m_ExportMap.m_Category.empty())
				Text(("Points: " + std::to_string(C.m_ExportMap.m_Cost)).c_str(), 940, 241, 32);
			std::string Type = C.m_Category.empty() ? C.Label() : C.m_Category;
			if(C.m_Stars > 0)
				Type += "   " + std::to_string(C.m_Stars) + " ★";
			Text(Type.c_str(), 358, 355, 32, Accent, 785);
			Text(C.m_Date.c_str(), 811, 353, 29, 0xc6bfd2);
			FT_Done_Face(Face);
		}
		if(Lib)
			FT_Done_FreeType(Lib);
		free(Bytes);
		return Ok;
	}
	static bool CopyImage(const CImageInfo &I)
	{
#if defined(CONF_FAMILY_WINDOWS)
		struct CDib
		{
			uint32_t biSize;
			int32_t biWidth, biHeight;
			uint16_t biPlanes, biBitCount;
			uint32_t Fields[6];
		};
		static_assert(sizeof(CDib) == 40);
		const size_t N = I.m_Width * I.m_Height;
		CByteBufferWriter Encoded;
		const UINT PngFormat = RegisterClipboardFormatW(L"PNG");
		HGLOBAL Png = nullptr;
		if(PngFormat && CImageLoader::SavePng(Encoded, I))
		{
			Png = GlobalAlloc(GMEM_MOVEABLE, Encoded.Size());
			if(Png)
			{
				if(void *Dest = GlobalLock(Png))
				{
					std::memcpy(Dest, Encoded.Data(), Encoded.Size());
					GlobalUnlock(Png);
				}
				else
				{
					GlobalFree(Png);
					Png = nullptr;
				}
			}
		}
		HGLOBAL Block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(CDib) + 4 * N);
		if(!Block)
		{
			if(Png)
				GlobalFree(Png);
			return false;
		}
		auto H = (CDib *)GlobalLock(Block);
		if(!H)
		{
			GlobalFree(Block);
			if(Png)
				GlobalFree(Png);
			return false;
		}
		H->biSize = sizeof(*H);
		H->biWidth = I.m_Width;
		H->biHeight = I.m_Height;
		H->biPlanes = 1;
		H->biBitCount = 32;
		auto D = (unsigned char *)(H + 1);
		for(size_t n = 0; n < N; n++)
		{
			auto P = I.m_pData + 4 * (N - I.m_Width - n / I.m_Width * I.m_Width + n % I.m_Width);
			*D++ = P[2];
			*D++ = P[1];
			*D++ = P[0];
			*D++ = 255;
		}
		GlobalUnlock(Block);
		bool Ok = false;
		HWND W = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), nullptr);
		if(W && OpenClipboard(W))
		{
			if(EmptyClipboard())
			{
				if(Png && SetClipboardData(PngFormat, Png))
					Png = nullptr;
				Ok = SetClipboardData(CF_DIB, Block) != nullptr;
			}
			CloseClipboard();
		}
		if(Png)
			GlobalFree(Png);
		if(W)
			DestroyWindow(W);
		if(!Ok)
			GlobalFree(Block);
		return Ok;
#else
		return false;
#endif
	}
	static constexpr const char *Dir = "finish-cards";
	static std::string Path(const CResult &A) { return std::string(Dir) + "/" + A.m_Id; }
	void CTask::Run()
	{
		auto &A = m_Card;
		const std::string P = Path(A);
		m_S->CreateFolder(Dir, IStorage::TYPE_SAVE);
		if(m_Op == SCAN)
		{
			m_Catalog = ReadCatalog(m_S);
			m_S->ListDirectory(IStorage::TYPE_SAVE, Dir, [](const char *Name, int IsDir, int, void *User) {
   auto &J=*static_cast<CTask*>(User);
   std::string Id=Name;
   constexpr std::string_view Suffix=".card";
   if(IsDir||Id.size()<=Suffix.size()||!Id.ends_with(Suffix))return 0;
   Id.resize(Id.size()-Suffix.size());
   if(Id.size()>68)return 0;
   if(Id.starts_with("kog-")){if(Id.size()!=68||Id.find_first_not_of("0123456789abcdef",4)!=Id.npos)return 0;}else if(Id.find_first_not_of("0123456789-")!=std::string::npos)return 0;
   CResult R;R.m_Id=Id;
   auto Base=Path(R);
   if(!J.m_S->FileExists((Base+".png").c_str(),IStorage::TYPE_SAVE))return 0;
   auto F=J.m_S->OpenFile((Base+".card").c_str(),IOFLAG_READ,IStorage::TYPE_SAVE);
   if(!F)return 0;
   char B[2048]{};auto N=io_read(F,B,sizeof(B)-1);io_close(F);
   if(!N||!str_utf8_check(B))return 0;
   std::istringstream In(B);
   In.getline(R.m_Name,sizeof(R.m_Name));In.getline(R.m_Map,sizeof(R.m_Map));
   if(In>>R.m_Time>>R.m_Kind>>R.m_Stars>>R.m_Points && R.m_Time>0){
    std::string Version;
 if(In>>Version&&Version=="V2"){
 std::string Skin;
 if(!(In>>R.m_Body>>R.m_Feet>>R.m_ExportMap.m_Cost>>std::quoted(R.m_Date)>>std::quoted(Skin)>>std::quoted(R.m_Category)>>std::quoted(R.m_ExportMap.m_Author)))return 0;
 str_copy(R.m_Skin,Skin.c_str());R.m_ExportMap.m_Stars=R.m_Stars;R.m_ExportMap.m_Category=R.m_Category;
 }
 if(R.m_Date.empty() && !Id.starts_with("kog-")){
  char Date[32];
  const auto Stamp=std::strtoll(Id.c_str(),nullptr,10);
  if(Stamp>0 && Stamp<4102444800LL){
   str_timestamp_ex(Stamp,Date,sizeof(Date),"%Y-%m-%d %H:%M:%S");
   R.m_Date=Date;
  }
 }
 if(auto ImageFile=J.m_S->OpenFile((Base+".png").c_str(),IOFLAG_READ,IStorage::TYPE_SAVE)){
  unsigned char Header[24]{};
  const auto Size=io_read(ImageFile,Header,sizeof(Header));
  io_close(ImageFile);
  if(Size==sizeof(Header) && std::memcmp(Header+16,"\x00\x00\x02\xd0\x00\x00\x00\xf0",8)==0)
   J.m_Refresh.push_back(R);
 }
 R.m_Fav=J.m_S->FileExists((Base+".fav").c_str(),IStorage::TYPE_SAVE);
    J.m_Items.push_back(std::move(R));
   }
   return 0; }, this);
			std::sort(m_Items.begin(), m_Items.end(), [](auto &L, auto &R) { return L.m_Id > R.m_Id; });
			m_Ok = true;
			return;
		}
		auto Write = [&](const char *Ext, const std::string &Data) {
			auto F = m_S->OpenFile((P + Ext).c_str(), IOFLAG_WRITE, IStorage::TYPE_SAVE);
			if(!F)
				return false;
			bool Ok = io_write(F, Data.data(), Data.size()) == Data.size();
			io_close(F);
			return Ok;
		};
		auto Remove = [&](const char *Ext) { return m_S->RemoveFile((P + Ext).c_str(), IStorage::TYPE_SAVE); };
		if(m_Op == STAR)
		{
			m_Ok = A.m_Fav ? Remove(".fav") : Write(".fav", "1");
			return;
		}
		if(m_Op == REMOVE)
		{
			m_Ok = Remove(".png");
			if(m_Ok)
			{
				Remove(".card");
				if(A.m_Fav)
					Remove(".fav");
			}
			return;
		}
		if(m_Op == REFRESH)
		{
			// Replace only the image after successful encoding. Never rewrite .card or .fav.
			const auto Temp = P + ".png.tmp";
			const auto Target = P + ".png";
			if(!m_S->FileExists(Target.c_str(), IStorage::TYPE_SAVE) || !Paint(m_S, A, m_Image))
				return;
			CByteBufferWriter Encoded;
			if(!CImageLoader::SavePng(Encoded, m_Image))
				return;
			const auto Out = m_S->OpenFile(Temp.c_str(), IOFLAG_WRITE, IStorage::TYPE_SAVE);
			if(!Out)
				return;
			const bool Complete = io_write(Out, Encoded.Data(), Encoded.Size()) == Encoded.Size();
			const bool Closed = io_close(Out) == 0;
			m_Ok = Complete && Closed && m_S->RenameFile(Temp.c_str(), Target.c_str(), IStorage::TYPE_SAVE);
			if(!m_Ok)
				Remove(".png.tmp");
			return;
		}
		if(m_Op == WRITE)
		{
			if(m_S->FileExists((P + ".png").c_str(), IStorage::TYPE_SAVE) || !Paint(m_S, A, m_Image))
				return;
			if(!CImageLoader::SavePng(m_S->OpenFile((P + ".png").c_str(), IOFLAG_WRITE, IStorage::TYPE_SAVE), (P + ".png").c_str(), m_Image))
				return;
			char B[512];
			str_format(B, sizeof(B), "%s\n%s\n%d %d %d %d", A.m_Name, A.m_Map, A.m_Time, A.m_Kind, A.m_Stars, A.m_Points);
			std::ostringstream Out;
			Out << B << "\nV2 " << A.m_Body << ' ' << A.m_Feet << ' ' << A.m_ExportMap.m_Cost << ' ' << std::quoted(A.m_Date) << ' ' << std::quoted(A.m_Skin) << ' ' << std::quoted(A.m_Category) << ' ' << std::quoted(A.m_ExportMap.m_Author);
			m_Ok = Write(".card", Out.str());
			if(!m_Ok)
			{
				Remove(".png");
				return;
			}
			if(m_Copy)
				m_Copy = CopyImage(m_Image);
			return;
		}
		if(!ReadPng(m_S, P + ".png", m_Image, true) || !((m_Image.m_Width == 1200 && m_Image.m_Height == 400) || (m_Image.m_Width == 720 && m_Image.m_Height == 240)))
			return;
		if(m_Op == LOAD)
			ResizeImage(m_Image, 480, 160);
		m_Ok = m_Op == LOAD || m_Op == FULL || CopyImage(m_Image);
	}
	void Pump(IEngine *E, IStorage *S, IGraphics *G)
	{
		if(Worker)
		{
			if(!Worker->Done())
				return;
			auto J = std::move(Worker);
			auto &A = J->m_Card;
			if(J->m_Op == WRITE && A.m_Id.starts_with("kog-"))
			{
				if(J->m_Ok)
					Saved++;
				else
					Errors++;
			}
			if(J->m_Ok && (J->m_Op == REFRESH || J->m_Op == REMOVE))
			{
				std::erase_if(Cache, [&](auto &T) {
					if(T.m_Id != A.m_Id && T.m_Id != "full-" + A.m_Id)
						return false;
					G->UnloadTexture(&T.m_Texture);
					return true;
				});
				if(J->m_Op == REMOVE)
					std::erase_if(Refresh, [&](const auto &R) { return R.m_Id == A.m_Id; });
			}
			if(J->m_Op != LOAD && J->m_Op != FULL && J->m_Op != REFRESH && J->m_Op != COPY)
				Revision++;
			if(!J->m_Ok)
				Status = "Card operation failed";
			else if(J->m_Op == SCAN)
			{
				Catalog = J->m_Catalog;
				Items = std::move(J->m_Items);
				Refresh = std::move(J->m_Refresh);
				Scanned = true;
			}
			else if(J->m_Op == WRITE)
			{
				if(Scanned)
					Items.push_back(A);
				Status = J->m_Copy ? "Copied" : "Saved";
			}
			else if(J->m_Op == LOAD || J->m_Op == FULL)
			{
				if(J->m_Op == FULL)
					std::erase_if(Cache, [&](auto &T) {
						if(!T.m_Id.starts_with("full-"))
							return false;
						G->UnloadTexture(&T.m_Texture);
						return true;
					});
				if(Cache.size() >= 24)
				{
					G->UnloadTexture(&Cache.front().m_Texture);
					Cache.pop_front();
				}
				Cache.push_back({J->m_Op == FULL ? "full-" + A.m_Id : A.m_Id, G->LoadTextureRawMove(J->m_Image, 0, "Finish card")});
			}
			else if(J->m_Op == COPY)
				Status = "Copied";
			else if(J->m_Op == REMOVE)
				std::erase_if(Items, [&](auto &R) { return R.m_Id == A.m_Id; });
			else if(J->m_Op == STAR)
			{
				for(auto &R : Items)
					if(R.m_Id == A.m_Id)
						R.m_Fav = !A.m_Fav;
			}
		}
		if(Queue.empty() && Saving && Import && Import->Done())
		{
			if(Index < int(Import->m_Items.size()))
				Push(WRITE, Import->m_Items[Index++]);
			else
			{
				Saving = false;
				Import.reset();
				Status = Errors ? "Card operation failed" : "Saved";
			}
		}
		if(Queue.empty() && !Refresh.empty())
		{
			Push(REFRESH, Refresh.front());
			Refresh.pop_front();
		}
		if(Queue.empty())
			return;
		auto &Next = Queue.front();
		if(Next->m_Op == WRITE && Next->m_Card.m_Id == Current.m_Id && time_get() - Start < time_freq() * 2)
			return;
		Worker = Next;
		Queue.pop_front();
		Worker->m_S = S;
		E->AddJob(Worker);
	}
	void Finish(int Time, bool Record, int Diff, const char *Name, const char *Skin, int Body, int Feet)
	{
		if(Time <= 0 || !EroSession::LastMap[0])
			return;
		Start = time_get();
		Current = {};
		auto &A = Current;
		A.m_Time = Time;
		A.m_Body = Body;
		A.m_Feet = Feet;
		char Date[32];
		str_timestamp_format(Date, sizeof(Date), "%Y-%m-%d %H:%M:%S");
		A.m_Date = Date;
		A.m_Kind = Record ? (Diff == 0 ? 1 : 2) : 0;
		str_copy(A.m_Name, Name);
		str_copy(A.m_Map, EroSession::LastMap);
		str_copy(A.m_Skin, Skin);
		if(RatedMap == A.m_Map && RatedServer == EroSession::Server)
			A.m_Stars = Stars;
		A.m_Id = std::to_string(time_timestamp()) + "-" + std::to_string(Start);
		EroSession::SummaryUntil = Start + time_freq() * g_Config.m_EroFinishSeconds;
		int Mode = g_Config.m_EroFinishSave;
		if(Mode == 2 || A.m_Kind == Mode + 1)
			Push(WRITE, A);
	}
}
