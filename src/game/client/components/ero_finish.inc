// Included once at the end of gameclient.cpp. Only worker-owned buffers here.
#include <engine/gfx/image_loader.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <sstream>
#include <charconv>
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
		Image.m_Width = 720;
		Image.m_Height = 240;
		Image.m_Format = CImageInfo::FORMAT_RGBA;
		Image.Allocate();
		auto Pixel = [&](int X, int Y, int R, int G, int B, int A = 255) {
			if(X < 0 || Y < 0 || X >= 720 || Y >= 240)
				return;
			auto P = Image.m_pData + 4 * (720 * Y + X);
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
		for(int Y = 0; Y < 240; Y++)
			for(int X = 0; X < 720; X++)
			{
				int D = (X - 112) * (X - 112) + (Y - 124) * (Y - 124);
				if(X < 5)
					Pixel(X, Y, 237, 149, 187);
				else if(D < 84 * 84)
					Pixel(X, Y, 54, 41, 58);
				else
					Pixel(X, Y, 26, 24, 34);
			}
		auto Sprite = [&](const CImageInfo &A, int X, int Y, int W, int H, int U, int V, int UW, int VH, bool Flip = false) {
			for(int j = 0; j < H; j++)
				for(int i = 0; i < W; i++)
				{
					size_t x = (U * W + (Flip ? W - 1 - i : i) * UW) * A.m_Width / (8 * W);
					size_t y = (V * H + j * VH) * A.m_Height / (4 * H);
					auto P = A.m_pData + 4 * (y * A.m_Width + x);
					Pixel(X + i, Y + j, P[0], P[1], P[2], P[3]);
				}
		};
		CImageInfo Skin, Logo;
		bool Found = false;
		if(C.m_Skin[0] && str_valid_filename(C.m_Skin))
			for(auto Folder : {"skins/", "downloadedskins/"})
			{
				CImageInfo A;
				if(ReadPng(S, std::string(Folder) + C.m_Skin + ".png", A) && A.m_Width == 2 * A.m_Height)
				{
					Skin = std::move(A);
					Found = true;
					break;
				}
			}
		if(!Found && !ReadPng(S, "skins/default.png", Skin))
			return false;
		Sprite(Skin, 56, 142, 67, 34, 6, 1, 2, 1);
		Sprite(Skin, 55, 61, 112, 112, 0, 0, 3, 3);
		Sprite(Skin, 112, 143, 66, 33, 6, 1, 2, 1);
		Sprite(Skin, 110, 89, 30, 30, 2, 3, 1, 1);
		Sprite(Skin, 135, 89, 30, 30, 2, 3, 1, 1, true);
		if(ReadPng(S, "ero_flow.png", Logo))
			Sprite(Logo, 552, 17, 36, 36, 0, 0, 8, 4);
		void *Bytes = nullptr;
		unsigned Len = 0;
		if(!S->ReadFile("fonts/DejaVuSans.ttf", IStorage::TYPE_ALL, &Bytes, &Len))
			return false;
		FT_Library Lib = nullptr;
		FT_Face Face = nullptr;
		bool Ok = !FT_Init_FreeType(&Lib) && !FT_New_Memory_Face(Lib, (FT_Byte *)Bytes, Len, 0, &Face);
		if(Ok)
		{
			auto Text = [&](const char *P, int X, int Y, int Size, bool Accent = false) {
				FT_Set_Pixel_Sizes(Face, 0, Size);
				while(*P)
				{
					int Ch = str_utf8_decode(&P);
					if(Ch < 0 || FT_Load_Char(Face, Ch, FT_LOAD_RENDER))
						continue;
					auto G = Face->glyph;
					auto &B = G->bitmap;
					if(X + int(B.width) > 704)
						break;
					for(int j = 0; j < int(B.rows); j++)
						for(int i = 0; i < int(B.width); i++)
							Pixel(X + i + G->bitmap_left, Y + j - G->bitmap_top, 248, Accent ? 166 : 242, Accent ? 199 : 250, B.buffer[j * B.pitch + i]);
					X += G->advance.x >> 6;
				}
			};
			Text("EroClient", 592, 42, 20);
			Text(C.m_Name, 224, 50, 21, true);
			Text(C.m_Map, 222, 100, 33);
			Text(C.Title().c_str(), 222, 158, 31, true);
			Text(C.m_Date.empty() ? C.m_Caption.c_str() : C.m_Date.c_str(), 224, 205, 19);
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
		HGLOBAL Block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(CDib) + 4 * N);
		if(!Block)
			return false;
		auto H = (CDib *)GlobalLock(Block);
		if(!H)
		{
			GlobalFree(Block);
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
			Ok = EmptyClipboard() && SetClipboardData(CF_DIB, Block);
			CloseClipboard();
		}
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
			m_S->ListDirectory(IStorage::TYPE_SAVE, Dir, [](const char *Name, int IsDir, int, void *User) {
   auto &J=*static_cast<CTask*>(User);
   std::string Id=Name;
   if(IsDir||Id.size()<6||Id.size()>72||!Id.ends_with(".card"))return 0;
   Id.resize(Id.size()-5);
   if(Id.starts_with("kog-")){if(Id.size()!=68||Id.find_first_not_of("0123456789abcdef",4)!=Id.npos)return 0;}else if(Id.find_first_not_of("0123456789-")!=std::string::npos)return 0;
   CResult R;R.m_Id=Id;
   auto Base=Path(R);
   if(!J.m_S->FileExists((Base+".png").c_str(),IStorage::TYPE_SAVE))return 0;
   auto F=J.m_S->OpenFile((Base+".card").c_str(),IOFLAG_READ,IStorage::TYPE_SAVE);
   if(!F)return 0;
   char B[512]{};auto N=io_read(F,B,sizeof(B)-1);io_close(F);
   if(!N||!str_utf8_check(B))return 0;
   std::istringstream In(B);
   In.getline(R.m_Name,sizeof(R.m_Name));In.getline(R.m_Map,sizeof(R.m_Map));
   if(In>>R.m_Time>>R.m_Kind>>R.m_Stars>>R.m_Points && R.m_Time>0){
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
		if(m_Op == WRITE)
		{
			if(m_S->FileExists((P + ".png").c_str(), IStorage::TYPE_SAVE) || !Paint(m_S, A, m_Image))
				return;
			if(!CImageLoader::SavePng(m_S->OpenFile((P + ".png").c_str(), IOFLAG_WRITE, IStorage::TYPE_SAVE), (P + ".png").c_str(), m_Image))
				return;
			char B[512];
			str_format(B, sizeof(B), "%s\n%s\n%d %d %d %d", A.m_Name, A.m_Map, A.m_Time, A.m_Kind, A.m_Stars, A.m_Points);
			m_Ok = Write(".card", B);
			if(!m_Ok)
			{
				Remove(".png");
				return;
			}
			if(m_Copy)
				m_Copy = CopyImage(m_Image);
			return;
		}
		if(!ReadPng(m_S, P + ".png", m_Image, true) || m_Image.m_Width != 720 || m_Image.m_Height != 240)
			return;
		m_Ok = m_Op == LOAD || CopyImage(m_Image);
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
			if(J->m_Op != LOAD && J->m_Op != COPY)
				Revision++;
			if(!J->m_Ok)
				Status = "Card operation failed";
			else if(J->m_Op == SCAN)
			{
				Items = std::move(J->m_Items);
				Scanned = true;
			}
			else if(J->m_Op == WRITE)
			{
				if(Scanned)
					Items.push_back(A);
				Status = J->m_Copy ? "Copied" : "Saved";
			}
			else if(J->m_Op == LOAD)
			{
				if(Cache.size() >= 10)
				{
					G->UnloadTexture(&Cache.front().m_Texture);
					Cache.pop_front();
				}
				Cache.push_back({A.m_Id, G->LoadTextureRawMove(J->m_Image, 0, "Finish card")});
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
	void Finish(int Time, bool Record, int Diff, const char *Name, const char *Skin)
	{
		if(Time <= 0 || !EroSession::LastMap[0])
			return;
		Start = time_get();
		Current = {};
		auto &A = Current;
		A.m_Time = Time;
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
