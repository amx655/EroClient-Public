// Included inside Ero Market. Sprite geometry always comes from generated client data.
struct CMixPart
{
	const char *m_pLabel;
	int m_Id;
	int m_Count = 1;
};
constexpr CMixPart s_aGameParts[] = {
	{"Hammer", SPRITE_WEAPON_HAMMER_BODY}, {"Gun", SPRITE_WEAPON_GUN_BODY},
	{"Shotgun", SPRITE_WEAPON_SHOTGUN_BODY}, {"Grenade", SPRITE_WEAPON_GRENADE_BODY},
	{"Laser", SPRITE_WEAPON_LASER_BODY}, {"Ninja", SPRITE_WEAPON_NINJA_BODY},
	{"Hook head", SPRITE_HOOK_HEAD}, {"Hook chain", SPRITE_HOOK_CHAIN},
	{"Gun projectile", SPRITE_WEAPON_GUN_PROJ}, {"Shotgun projectile", SPRITE_WEAPON_SHOTGUN_PROJ},
	{"Grenade projectile", SPRITE_WEAPON_GRENADE_PROJ}, {"Laser projectile", SPRITE_WEAPON_LASER_PROJ},
	{"Hammer cursor", SPRITE_WEAPON_HAMMER_CURSOR}, {"Gun cursor", SPRITE_WEAPON_GUN_CURSOR},
	{"Shotgun cursor", SPRITE_WEAPON_SHOTGUN_CURSOR}, {"Grenade cursor", SPRITE_WEAPON_GRENADE_CURSOR},
	{"Laser cursor", SPRITE_WEAPON_LASER_CURSOR}, {"Ninja cursor", SPRITE_WEAPON_NINJA_CURSOR},
	{"Gun flash", SPRITE_WEAPON_GUN_MUZZLE1, 3}, {"Shotgun flash", SPRITE_WEAPON_SHOTGUN_MUZZLE1, 3},
	{"Ninja flash", SPRITE_WEAPON_NINJA_MUZZLE1, 3}};
constexpr CMixPart s_aParticleParts[] = {
	{"Smoke", SPRITE_PART_SMOKE}, {"Shine", SPRITE_PART_SLICE}, {"Explosion", SPRITE_PART_EXPL01},
	{"Projectile trail", SPRITE_PART_BALL}, {"Death splashes", SPRITE_PART_SPLAT01, 3},
	{"Shell", SPRITE_PART_SHELL}, {"Air jump", SPRITE_PART_AIRJUMP}, {"Impact", SPRITE_PART_HIT01},
	{"Sparks (Extras)", SPRITE_PART_SPARKLE}};
constexpr CMixPart s_aTeeParts[] = {
	{"Body", SPRITE_TEE_BODY, 2}, {"Feet", SPRITE_TEE_FOOT, 2}, {"Hands", SPRITE_TEE_HAND, 2},
	{"Eyes", SPRITE_TEE_EYE_NORMAL, 6}};
constexpr unsigned char MIX_COLORS[][3] = {{255,255,255}, {255,160,194}, {153,206,255}, {156,239,194}, {209,172,255}, {255,208,125}};
constexpr size_t GamePaintSlot(size_t Part, int Frame = 0)
{
	size_t Slot = Frame;
	for(size_t i = 0; i < Part; ++i)
		Slot += s_aGameParts[i].m_Count;
	return Slot;
}
using CMixPaints = std::array<CSpritePaint, GamePaintSlot(std::size(s_aGameParts))>;
using CMixSelection = std::array<std::string, std::size(s_aGameParts)>;

std::string OriginalExtras(IStorage *S)
{
	std::string Name = g_Config.m_ClAssetExtras;
	if(Name.starts_with("mix_"))
		Name = Read(S, "ero-market/original-extras", 50);
	return Name.empty() || !str_valid_filename(Name.c_str()) ? "default" : Name;
}

class CMixJob final : public IJob
{
	IStorage *m_pStorage;
	bool m_Particles;
	std::string m_ExtrasBase;

public:
	bool Load(const std::string &Path, CImageInfo &Img, int GridX, int GridY)
	{
		IOHANDLE File = m_pStorage->OpenFile(Path.c_str(), IOFLAG_READ, IStorage::TYPE_ALL);
		if(!File)
			return false;
		const auto Size = io_length(File);
		std::string Data;
		if(Size > 0 && Size <= MAX_FILE)
		{
			Data.resize(Size);
			if(io_read(File, Data.data(), Size) != Size)
				Data.clear();
		}
		io_close(File);
		return Decode(Data, Img, nullptr) && Img.m_Format == CImageInfo::FORMAT_RGBA &&
			Img.m_Width % GridX == 0 && Img.m_Height % GridY == 0;
	}

	bool Compose(int Index, int Image, const CMixPart *pParts, int Count)
	{
		auto &Output = m_aAtlas[Index];
		const auto *pGrid = g_pData->m_aSprites[pParts[0].m_Id].m_pSet;
		const int Cols = pGrid->m_Gridx, Rows = pGrid->m_Gridy;
		const std::string Base = m_Tee ? "skins/default.png" : Index && !m_ExtrasBase.empty() ? m_ExtrasBase : g_pData->m_aImages[Image].m_pFilename;
		if(!Load(Base, Output, Cols, Rows) || (m_Tee && Output.m_Width != 2 * Output.m_Height))
			return false;
		std::map<std::string, std::vector<int>> Sources;
		for(int i = 0; i < Count; ++i)
		{
			const auto &Path = m_Selection[Index ? std::size(s_aParticleParts) - 1 : i];
			if(!Path.empty() && Path != Base)
				for(int j = 0; j < pParts[i].m_Count; ++j)
					Sources[Path].push_back(pParts[i].m_Id + j);
		}
		// Inspect headers first. Keep only one source decoded at a time.
		int Width = Output.m_Width, Height = Output.m_Height;
		for(const auto &Entry : Sources)
		{
			if(State() == STATE_ABORTED)
				return false;
			auto File = m_pStorage->OpenFile(Entry.first.c_str(), IOFLAG_READ, IStorage::TYPE_ALL);
			if(!File)
				return false;
			uint8_t aHeader[33];
			const auto Size = io_length(File);
			const bool ReadOk = Size >= 33 && Size <= MAX_FILE && io_read(File, aHeader, sizeof(aHeader)) == sizeof(aHeader);
			io_close(File);
			int W, H;
			if(!ReadOk || !PngHeader(aHeader, Size, MAPART, W, H) || W % Cols || H % Rows || (m_Tee && W != 2 * H))
				return false;
			Width = std::max(Width, W);
			Height = std::max(Height, H);
		}
		// Nearest keeps unselected atlas cells isolated, even at non-integer scales.
		SpriteQuality::Resize(Output, Width, Height, true);
		for(const auto &[Path, Ids] : Sources)
		{
			if(State() == STATE_ABORTED)
				return false;
			CImageInfo Source;
			if(!Load(Path, Source, Cols, Rows) || (m_Tee && Source.m_Width != 2 * Source.m_Height))
				return false;
			if(Source.m_Width > Output.m_Width || Source.m_Height > Output.m_Height)
				return false; // The file changed after the header pass.
			const int SX = Source.m_Width / Cols, SY = Source.m_Height / Rows;
			const int DX = Output.m_Width / Cols, DY = Output.m_Height / Rows;
			for(int Id : Ids)
			{
				const auto &S = g_pData->m_aSprites[Id];
				if(S.m_pSet != pGrid || S.m_W <= 0 || S.m_H <= 0 || S.m_X + S.m_W > Cols || S.m_Y + S.m_H > Rows)
					return false;
				// Crop before resampling so adjacent atlas cells never bleed into the replacement.
				CImageInfo Crop;
				Crop.m_Format = Source.m_Format;
				Crop.m_Width = S.m_W * SX;
				Crop.m_Height = S.m_H * SY;
				Crop.Allocate();
				Crop.CopyRectFrom(Source, S.m_X * SX, S.m_Y * SY, Crop.m_Width, Crop.m_Height, 0, 0);
				if(SX != DX || SY != DY)
					SpriteQuality::Resize(Crop, S.m_W * DX, S.m_H * DY, SpriteQuality::PixelArt(Crop));
				SpriteQuality::ProtectEdges(Crop);
				Output.CopyRectFrom(Crop, 0, 0, Crop.m_Width, Crop.m_Height, S.m_X * DX, S.m_Y * DY);
			}
		}
		if(!m_Tee && !m_Particles)
		{
			const int DX = Output.m_Width / Cols, DY = Output.m_Height / Rows;
			for(int i = 0; i < Count; ++i)
				for(int j = 0; j < pParts[i].m_Count; ++j)
				{
					const auto &A = g_pData->m_aSprites[pParts[i].m_Id + j];
					m_Paints[GamePaintSlot(i, j)].Apply(Output, A.m_X * DX, A.m_Y * DY, A.m_W * DX, A.m_H * DY);
				}
		}
		if(m_Tee)
		{
			for(int i = 0; i < 3; ++i)
			{
				const auto &A = g_pData->m_aSprites[pParts[i].m_Id];
				const int DX = Output.m_Width / Cols, DY = Output.m_Height / Rows;
				for(int y = A.m_Y*DY; y < (A.m_Y+A.m_H)*DY; ++y)
					for(int x = A.m_X*DX; x < (A.m_X+A.m_W)*DX; ++x)
						for(int k = 0; k < 3; ++k)
						{
							auto &V = Output.m_pData[4*(y*Output.m_Width+x)+k];
							V = V * MIX_COLORS[m_Tints[i]][k] / 255;
						}
			}
		}
		if(!Index || !Sources.empty())
		{
			CByteBufferWriter Writer;
			if(!CImageLoader::SavePng(Writer, Output) || Writer.Size() > MAX_FILE)
				return false;
			m_aData[Index].assign(reinterpret_cast<const char *>(Writer.Data()), Writer.Size());
		}
		return true;
	}

	void Run() override
	{
		if(m_Tee)
			m_Valid = Compose(0, IMAGE_GAME, s_aTeeParts, std::size(s_aTeeParts));
		else if(!m_Particles)
			m_Valid = Compose(0, IMAGE_GAME, s_aGameParts, std::size(s_aGameParts));
		else
			m_Valid = Compose(0, IMAGE_PARTICLES, s_aParticleParts, std::size(s_aParticleParts) - 1) &&
				Compose(1, IMAGE_EXTRAS, &s_aParticleParts[std::size(s_aParticleParts) - 1], 1);
	}

public:
	CMixSelection m_Selection;
	bool m_Valid = false, m_Tee = false;
	std::array<int, 3> m_Tints{};
	CMixPaints m_Paints{};
	CImageInfo m_aAtlas[2];
	std::string m_aData[2];
	CMixJob(IStorage *pStorage, bool Particles, const CMixSelection &Selection) :
		m_pStorage(pStorage), m_Particles(Particles), m_Selection(Selection)
	{
		Abortable(true);
		if(Particles)
		{
			const auto Original = OriginalExtras(pStorage);
			m_ExtrasBase = "assets/extras/" + Original + ".png";
			if(!pStorage->FileExists(m_ExtrasBase.c_str(), IStorage::TYPE_ALL))
				m_ExtrasBase.clear();
		}
	}
};

struct CMixSource
{
	std::string m_Path, m_Title, m_Normal, m_Tags;
	CAsset m_Atlas;
	CMixSource(std::string Path, const std::string &Title, const std::string &File, const std::string &Tags, int Sprite) :
		m_Path(std::move(Path)), m_Title(Title), m_Normal(EroMixSearch::Form(Title.c_str(), EroMixSearch::NORMAL)),
		m_Tags(EroMixSearch::Form(Tags.c_str(), EroMixSearch::NORMAL))
	{
		const auto *pSet = g_pData->m_aSprites[Sprite].m_pSet;
		const char *apAliases[] = {"pink rose розовый роза", "red crimson красный алый", "blue azure синий голубой", "green lime зеленый зелёный", "black dark черный тёмный темный", "white light белый светлый", "gold golden золото золотой", "fire flame огонь пламя", "ice frost лед лёд мороз", "sakura cherry сакура вишня", "confetti конфетти", "classic классический классика"};
		const std::string Words = " " + m_Normal + " ";
		for(const char *pAliases : apAliases)
		{
			std::istringstream Tokens(pAliases);
			for(std::string Word; Tokens >> Word;)
				if(Words.find(" " + Word + " ") != std::string::npos)
				{
					m_Tags += std::string(" ") + pAliases;
					break;
				}
		}
		m_Atlas.m_Name = Title;
		m_Atlas.m_Hash = Digest(File.data(), File.size());
		m_Atlas.m_Local = true;
		m_Atlas.m_MixPath = File;
		m_Atlas.m_GridX = pSet->m_Gridx;
		m_Atlas.m_GridY = pSet->m_Gridy;
	}
};

// One decode per installed atlas per scan, never per draw or per category.
class CMixIndex final : public IJob
{
public:
	IStorage *m_pStorage;
	const CMixPart *m_pParts;
	int m_Count;
	std::vector<std::string> m_vPaths;
	std::vector<CMixSelection> m_vKeys;
	CMixIndex(IStorage *S, const CMixPart *Parts, int Count, const std::vector<CMixSource> &Sources) :
		m_pStorage(S), m_pParts(Parts), m_Count(Count)
	{
		Abortable(true);
		for(const auto &Source : Sources)
			m_vPaths.push_back(Source.m_Atlas.m_MixPath);
	}
	void Run() override
	{
		CMixJob Loader(m_pStorage, false, {});
		const auto *Grid = g_pData->m_aSprites[m_pParts[0].m_Id].m_pSet;
		m_vKeys.resize(m_vPaths.size());
		for(size_t n = 0; n < m_vPaths.size() && State() != STATE_ABORTED; ++n)
		{
			CImageInfo Img;
			if(!Loader.Load(m_vPaths[n], Img, Grid->m_Gridx, Grid->m_Gridy) || (m_pParts == s_aTeeParts && Img.m_Width != 2 * Img.m_Height))
				continue;
			const int X = Img.m_Width/Grid->m_Gridx, Y = Img.m_Height/Grid->m_Gridy;
			for(int i = 0; i < m_Count; ++i)
			{
				std::string Pixels = std::to_string(X)+"x"+std::to_string(Y)+":";
				for(int j = 0; j < m_pParts[i].m_Count; ++j)
				{
					const auto &A = g_pData->m_aSprites[m_pParts[i].m_Id+j];
					if(A.m_pSet != Grid || A.m_X + A.m_W > Grid->m_Gridx || A.m_Y + A.m_H > Grid->m_Gridy)
						continue;
					for(int y = A.m_Y*Y; y < (A.m_Y+A.m_H)*Y; ++y)
						Pixels.append(reinterpret_cast<const char *>(Img.m_pData+4*(y*Img.m_Width+A.m_X*X)), 4*A.m_W*X);
				}
				m_vKeys[n][i] = Digest(Pixels.data(), Pixels.size());
			}
		}
	}
};

struct CMixer
{
	std::shared_ptr<CMixIndex> m_Index[2];
	bool m_Ready[2]{};
	std::array<int, 3> m_Tints{};
	CMixPaints m_Paints{};
	int m_Emotion = 0;
	int m_PaintFrame = 0;
	bool m_Compare = false;
	int m_Part = 0, m_Slot = 0;
	unsigned m_Revision = ~0u;
	CMixSelection m_Selected{};
	std::vector<CMixSource> m_vSources, m_vExtras;
	std::shared_ptr<CMixJob> m_Job;
	std::string m_aNames[4], m_Prefix, m_LastQuery;
	CLineInputBuffered<64> m_Query;
	CLineInputBuffered<48> m_Name;
	std::set<std::string> m_Stars;
	std::vector<int> m_vMatches;
	std::array<std::array<int, 2>, std::size(s_aGameParts)> m_Offsets{};
	int m_FilterPart = -1, m_FilterOffset = 0;
	bool m_Favorites = false, m_Moved = false;
	void Clear(CGameClient *G)
	{
		if(m_Moved)
		{
			std::string Data;
			for(const auto &Pair : m_Offsets)
				Data += std::to_string(Pair[0]) + " " + std::to_string(Pair[1]) + "\n";
			Store(G->Storage(), m_Prefix + "positions", Data);
			m_Moved = false;
		}
		if(m_Job)
			m_Job->Abort();
		m_Job.reset();
	}
};
CMixer s_aMixers[3];

void RenderMixer(CGameClient *G, CUIRect View, int Mode, int Size, bool Ribbon)
{
	const bool Tee = Mode == 2, Particles = Mode == 1;
	auto &M = s_aMixers[Mode];
	auto *S = G->Storage();
	const int Kind = Tee ? SKIN : Particles ? PARTICLES : GAME;
	const auto *pParts = Tee ? s_aTeeParts : Particles ? s_aParticleParts : s_aGameParts;
	const int Count = Tee ? std::size(s_aTeeParts) : Particles ? std::size(s_aParticleParts) : std::size(s_aGameParts);
	const std::string Dir = std::string(CATEGORIES[Kind].m_pDir) + "/";
	const auto NamePath = [&](int I) { return M.m_Prefix + std::to_string(I) + ".name"; };
	const auto ValidTitle = [](const std::string &Title) {
		return Title.size() < 48 && str_utf8_check(Title.c_str()) && *str_utf8_skip_whitespaces(Title.c_str()) &&
			Title.find_first_of("\r\n\t") == std::string::npos;
	};
	const bool First = M.m_Prefix.empty();
	if(First)
	{
		M.m_Prefix = Tee ? "ero-market/tee-" : Particles ? "ero-market/particles-" : "ero-market/game-";
		for(int i = 0; i < 4; ++i)
		{
			const auto Name = Read(S, NamePath(i), 48);
			if(ValidTitle(Name))
				M.m_aNames[i] = Name;
		}
		std::istringstream Stars(Read(S, M.m_Prefix + "stars", 4194304));
		for(std::string Star; std::getline(Stars, Star);)
			if(Star.size() > 32 && Star.size() < 40)
				M.m_Stars.insert(Star);
		std::istringstream Positions(Read(S, M.m_Prefix + "positions", 1024));
		for(auto &Pair : M.m_Offsets)
			Positions >> Pair[0] >> Pair[1];
	}
	if(M.m_Revision != Market.m_Revision)
	{
		M.m_Revision = Market.m_Revision;
		M.m_FilterPart = -1;
		M.m_vSources.clear();
		M.m_vExtras.clear();
		M.m_vSources.emplace_back("", Localize("Default"), Tee ? "skins/default.png" : Particles ? "particles.png" : "game.png",
			"default standard original stock классика стандарт оригинал дефолт", pParts[0].m_Id);
		std::set<std::string> Seen;
		for(const auto &[Key, A] : Market.m_Library)
			if(A.m_Kind == Kind && !str_startswith_nocase(A.LocalName().c_str(), "mix_") && Market.m_Installed.count(Key) && Seen.insert(A.Path()).second)
				M.m_vSources.emplace_back(A.Path(), A.m_Name, A.Path(), A.m_Author + " " + A.m_Tags + (A.m_Local ? " local местный" : " market teedata"), pParts[0].m_Id);
		if(Particles)
		{
			const auto Base = "assets/extras/" + OriginalExtras(S) + ".png";
			M.m_vExtras.emplace_back("", Localize("Original"), S->FileExists(Base.c_str(), IStorage::TYPE_ALL) ? Base : "extras.png",
				"default original стандарт оригинал", SPRITE_PART_SPARKLE);
			S->ListDirectory(IStorage::TYPE_ALL, "assets/extras", [](const char *pName, int IsDir, int, void *pUser) {
				auto &Sources = static_cast<CMixer *>(pUser)->m_vExtras;
				if(!IsDir && !str_startswith_nocase(pName, "mix_") && str_valid_filename(pName) && str_endswith(pName, ".png") && Sources.size() < 1024)
				{
					const auto Path = std::string("assets/extras/") + pName;
					Sources.emplace_back(Path, std::string(pName, str_length(pName) - 4), Path, "extras", SPRITE_PART_SPARKLE);
				}
				return 0;
			}, &M);
		}
		for(int i = 0; i <= int(Particles); ++i)
		{
			if(M.m_Index[i])
				M.m_Index[i]->Abort();
			M.m_Ready[i] = false;
			for(auto &Source : (i ? M.m_vExtras : M.m_vSources))
				Source.m_Atlas.m_Id = int(M.m_Revision);
			M.m_Index[i] = std::make_shared<CMixIndex>(S, i ? pParts + Count - 1 : pParts, i ? 1 : Count - int(Particles), i ? M.m_vExtras : M.m_vSources);
			G->Engine()->AddJob(M.m_Index[i]);
		}
	}
	auto SlotPath = [&](int Slot) { return M.m_Prefix + std::to_string(Slot) + ".mix"; };
	auto Apply = [&](const std::string &Name, const std::string &Extras) {
		if(Tee)
			return;
		if(Particles)
		{
			str_copy(g_Config.m_ClAssetParticles, Name.c_str());
			G->LoadParticlesSkin(Name.c_str());
			const auto Original = OriginalExtras(S);
			const auto &Target = Extras.empty() ? Original : Extras;
			if(Target != g_Config.m_ClAssetExtras)
			{
				if(!Extras.empty())
					Store(S, "ero-market/original-extras", Original);
				str_copy(g_Config.m_ClAssetExtras, Target.c_str());
				G->LoadExtrasSkin(Target.c_str());
			}
		}
		else
		{
			str_copy(g_Config.m_ClAssetGame, Name.c_str());
			G->LoadGameSkin(Name.c_str());
		}
	};
	if(M.m_Job && M.m_Job->State() == IJob::STATE_DONE)
	{
		auto Job = std::move(M.m_Job);
		bool Ok = Job->m_Valid;
		if(Ok)
		{
			std::string aNames[2];
			for(int i = 0; i < 2 && Ok; ++i)
			{
				const auto &Bytes = Job->m_aData[i];
				if(Bytes.empty())
					continue;
				aNames[i] = "mix_" + Digest(Bytes.data(), Bytes.size()).substr(0, Tee ? 18 : 32);
				const std::string Path = (i ? "assets/extras/" : Dir) + aNames[i] + ".png";
				if(i)
					S->CreateFolder("assets/extras", IStorage::TYPE_SAVE);
				Ok = S->FileExists(Path.c_str(), IStorage::TYPE_ALL) ? Read(S, Path, MAX_FILE) == Bytes : Store(S, Path, Bytes);
			}
			std::string Recipe = aNames[0] + "\n" + aNames[1] + "\n";
			for(const auto &Path : Job->m_Selection)
				Recipe += Path + "\n";
			if(Tee)
				for(int T : Job->m_Tints) Recipe += std::to_string(T) + "\n";
			if(Mode == 0)
			{
				Recipe += "paint-v1\n";
				for(const auto &P : Job->m_Paints)
					Recipe += std::to_string(P.m_Hue) + " " + std::to_string(P.m_Opacity) + " " +
						std::to_string(P.m_Light) + " " + std::to_string(P.m_Saturation) + "\n";
			}
			if(Ok && (Ok = Store(S, SlotPath(M.m_Slot), Recipe)))
			{
				Apply(aNames[0], aNames[1]);
				Market.Scan(G, true);
				Market.m_Status = "Saved";
			}
		}
		if(!Ok)
			Market.m_Status = "Invalid or incompatible PNG";
	}
	const auto Theme = EroBrowserStyle::Palette();
	CUIRect Row, Cell, Left, Right;
	static CButtonContainer s_aSlots[4], s_aParts[24], s_aActions[8];
	View.HSplitTop(28, &Row, &View);
	for(int i = 0; i < 4; ++i)
	{
		Row.VSplitLeft(View.w / 4, &Cell, &Row);
		char aTitle[64];
		str_format(aTitle, sizeof(aTitle), "%s %d", Localize("Set"), i + 1);
		const bool Clicked = Button(G, s_aSlots[i], Cell, M.m_aNames[i].empty() ? aTitle : M.m_aNames[i].c_str(), M.m_Slot == i);
		if((Clicked || (First && i == 0)) && !M.m_Job)
		{
			M.m_Name.Set(M.m_aNames[i].c_str());
			M.m_Slot = i;
			std::istringstream Recipe(Read(S, SlotPath(i), 8192));
			std::string Name, Extras;
			std::getline(Recipe, Name);
			std::getline(Recipe, Extras);
			M.m_Selected = {};
			for(int j = 0; j < Count; ++j)
			{
				std::string Path;
				std::getline(Recipe, Path);
				const auto Folder = pParts[j].m_Id == SPRITE_PART_SPARKLE ? std::string("assets/extras/") : Dir;
				if(Path.starts_with(Folder) && Path.ends_with(".png") && str_valid_filename(Path.c_str() + Folder.size()))
					M.m_Selected[j] = Path;
			}
			if(Tee)
			{
				M.m_Tints = {};
				for(auto &T : M.m_Tints)
					if(!(Recipe >> T) || T < 0 || T >= 6) T = 0;
			}
			if(Mode == 0)
			{
				M.m_Paints = {};
				M.m_Compare = false;
				std::string Version;
				if(Recipe >> Version && Version == "paint-v1")
					for(auto &P : M.m_Paints)
					{
						CSpritePaint T;
						if(!(Recipe >> T.m_Hue >> T.m_Opacity >> T.m_Light >> T.m_Saturation))
							break;
						if(T.m_Hue >= -1 && T.m_Hue <= 360 && T.m_Opacity >= 0 && T.m_Opacity <= 100 &&
							T.m_Light >= 0 && T.m_Light <= 200 && T.m_Saturation >= 0 && T.m_Saturation <= 200)
							P = T;
					}
			}
			auto Valid = [&](const std::string &N, const std::string &Folder) {
				return N.size() == 36 && N.starts_with("mix_") && str_valid_filename(N.c_str()) && S->FileExists((Folder + N + ".png").c_str(), IStorage::TYPE_SAVE);
			};
			if(Clicked && Valid(Name, Dir) && (Extras.empty() || Valid(Extras, "assets/extras/")))
				Apply(Name, Extras);
			if(Clicked)
				Market.m_Status = Name.empty() ? "Empty set" : "Set selected";
		}
	}
	View.HSplitTop(5, nullptr, &View);
	View.VSplitLeft(std::min(152.f, View.w * .24f), &Left, &View);
	View.VSplitLeft(6, nullptr, &View);
	View.VSplitRight(std::min(175.f, View.w * .31f), &View, &Right);
	View.VSplitRight(6, &View, nullptr);
	Left.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 6);
	Left.Margin(4, &Left);
	static CScrollRegion s_aScroll[3];
	auto &Scroll = s_aScroll[Mode];
	const auto Style = EroBrowserStyle::ScrollStyle();
	Scroll.Begin(&Left, &Style);
	const char *apEffects[] = {FontIcon::LAYER_GROUP, FontIcon::STAR, FontIcon::CIRCLE_PLAY, FontIcon::SLASH,
		FontIcon::HEART_CRACK, FontIcon::DICE_ONE, FontIcon::ARROWS_UP_DOWN, FontIcon::CIRCLE, FontIcon::STAR};
	for(int i = 0; i < Count; ++i)
	{
		Left.HSplitTop(23, &Cell, &Left);
		static const char *apGame[] = {FontIcon::BRUSH, FontIcon::DICE_ONE, FontIcon::DICE_THREE, FontIcon::CIRCLE, FontIcon::SLASH, FontIcon::STAR};
		const char *pIcon = Particles ? apEffects[i] : i < 6 ? apGame[i] :
			i < 8 ? FontIcon::ARROWS_LEFT_RIGHT : i < 12 ? FontIcon::CIRCLE_PLAY : i < 18 ? FontIcon::EYE : FontIcon::STAR;
		if(Scroll.AddRect(Cell) && Button(G, s_aParts[i], Cell, Localize(pParts[i].m_pLabel), i == M.m_Part, pIcon))
			M.m_Part = i;
	}
	if(Tee && M.m_Part < 3)
	{
		static CButtonContainer s_aTint[6];
		for(int i = 0; i < 6; ++i)
		{
			Left.HSplitTop(22, &Cell, &Left);
			if(!Scroll.AddRect(Cell)) continue;
			if(Button(G, s_aTint[i], Cell, "", M.m_Tints[M.m_Part] == i) && !M.m_Job)
				M.m_Tints[M.m_Part] = i;
			Cell.Margin(7, &Cell);
			const auto &T = MIX_COLORS[i];
			Cell.Draw(ColorRGBA(T[0]/255.f,T[1]/255.f,T[2]/255.f,1), IGraphics::CORNER_ALL, 4);
		}
	}
	Scroll.End();

	const auto &Part = pParts[M.m_Part];
	auto &Sources = Part.m_Id == SPRITE_PART_SPARKLE ? M.m_vExtras : M.m_vSources;
	auto &Chosen = M.m_Selected[M.m_Part];
	auto StarKey = [&](int I) { return std::to_string(M.m_Part) + ":" + Sources[I].m_Atlas.m_Hash; };
	View.HSplitTop(28, &Row, &View);
	Row.VSplitRight(std::min(108.f, Row.w * .38f), &Row, &Cell);
	if(Button(G, s_aActions[2], Cell, Localize("Favorites"), M.m_Favorites, FontIcon::STAR))
	{
		M.m_Favorites = !M.m_Favorites;
		M.m_FilterPart = -1;
	}
	Row.Margin(3, &Row);
	M.m_Query.SetEmptyText(Localize("Name or author"));
	G->Ui()->DoEditBox(&M.m_Query, &Row, 12, IGraphics::CORNER_ALL, {}, &SECONDARY);
	const int Extra = Part.m_Id == SPRITE_PART_SPARKLE;
	const auto &Index = M.m_Index[Extra];
	if(!M.m_Ready[Extra] && Index && Index->State() == IJob::STATE_DONE)
	{
		M.m_Ready[Extra] = true;
		M.m_FilterPart = -1;
	}
	if(M.m_FilterPart != M.m_Part || M.m_LastQuery != M.m_Query.GetString())
	{
		M.m_FilterOffset = 0;
		M.m_LastQuery = M.m_Query.GetString();
		M.m_FilterPart = M.m_Part;
		const EroMixSearch::CQuery Query(M.m_LastQuery.c_str());
		const char *apTags[] = {"дым smoke fog", "блеск shine glow", "взрыв explosion blast", "след trail trace",
			"смерть death splat", "гильза shell", "прыжок jump", "попадание hit impact", "искры sparks sparkle"};
		const char *apWeapons[] = {"hammer молот молоток", "gun pistol пистолет пушка", "shotgun дробовик дробь",
			"grenade граната гранатомёт", "laser лазер луч", "ninja ниндзя"};
		std::string Tags = Part.m_pLabel;
		if(Tee)
			Tags += std::string(" tee скин ") + Localize(Part.m_pLabel);
		else if(Particles)
			Tags += std::string(" частицы particles ") + apTags[M.m_Part];
		else if(M.m_Part == 6 || M.m_Part == 7)
			Tags += M.m_Part == 6 ? " крюк хук hook" : " цепь цепочка chain";
		else
		{
			const int Weapon = M.m_Part < 6 ? M.m_Part : M.m_Part < 12 ? M.m_Part - 7 :
				M.m_Part < 18 ? M.m_Part - 12 : M.m_Part == 20 ? 5 : M.m_Part - 17;
			Tags += std::string(" ") + apWeapons[Weapon];
			Tags += M.m_Part < 6 ? " weapon оружие" : M.m_Part < 12 ? " пуля снаряд bullet" :
				M.m_Part < 18 ? " прицел курсор crosshair aim" : " вспышка muzzle";
		}
		Tags = " " + EroMixSearch::Form(Tags.c_str(), EroMixSearch::NORMAL);
		std::vector<int> aRanks[7];
		for(int i = 0; i < (int)Sources.size(); ++i)
		{
			if(M.m_Favorites && !M.m_Stars.count(StarKey(i)))
				continue;
			const int Score = Query.Score(Sources[i].m_Normal, Sources[i].m_Tags + Tags);
			if(Score >= 0)
				aRanks[Score].push_back(i);
		}
		M.m_vMatches.clear();
		std::map<std::string, size_t> SeenPixels;
		for(const auto &Rank : aRanks)
			for(int I : Rank)
			{
				if(M.m_Ready[Extra])
				{
					const auto &Hash = Index->m_vKeys[I][Extra ? 0 : M.m_Part];
					if(Hash.empty()) continue;
					auto [It, New] = SeenPixels.emplace(Hash, M.m_vMatches.size());
					if(!New)
					{
						int &Old = M.m_vMatches[It->second];
						if(Sources[I].m_Path == Chosen || (Sources[Old].m_Path != Chosen && M.m_Stars.count(StarKey(I))))
							Old = I;
						continue;
					}
				}
				M.m_vMatches.push_back(I);
			}
	}

	std::set<std::string> Visible;
	// Cache the isolated crop, not a filtered copy of the entire sheet.
	auto Preview = [](const CMixSource &Source, int Id) {
		auto Atlas = Source.m_Atlas;
		const auto &A = g_pData->m_aSprites[Id];
		Atlas.m_CropX = A.m_X;
		Atlas.m_CropY = A.m_Y;
		Atlas.m_CropW = A.m_W;
		Atlas.m_CropH = A.m_H;
		Atlas.m_SpriteId = Id;
		return Atlas;
	};
	const int Frame = Tee ? (M.m_Part == 3 ? M.m_Emotion : 0) : g_Config.m_EroTransitions && !g_Config.m_EroReduceFlash && Part.m_Count > 1 ?
		int(std::fmod(EroMotion::Now() * 3, double(Part.m_Count))) : 0;
	const int SpriteId = Part.m_Id + Frame;
	auto Sprite = [&](const CMixSource &Source, CUIRect Box, int FixedFrame = -1, const CSpritePaint *pPaint = nullptr) {
		const int Id = FixedFrame < 0 ? SpriteId : Part.m_Id + FixedFrame;
		const auto &A = g_pData->m_aSprites[Id];
		auto Atlas = Preview(Source, Id);
		if(pPaint)
			Atlas.m_Paint = *pPaint;
		const auto Key = Atlas.Key();
		Visible.insert(Key);
		// Retain other animation frames while their card is visible.
		if(!Tee && Part.m_Count > 1 && g_Config.m_EroTransitions && !g_Config.m_EroReduceFlash)
			for(int i = 0; i < Part.m_Count; ++i)
				if(i != Frame)
					Visible.insert(Preview(Source, Part.m_Id + i).Key());
		Market.RequestPreview(G, Atlas, false);
		auto It = Market.m_Textures.find(Key);
		if(It == Market.m_Textures.end())
		{
			Text(G, Box, Market.m_Failed.count(Key) ? "!" : "…", 14, TEXTALIGN_MC);
			return;
		}
		const float Scale = std::min(Box.w / A.m_W, Box.h / A.m_H) * .82f;
		auto *Gr = G->Graphics();
		Gr->TextureSet(It->second);
		Gr->QuadsBegin();
		const float Fade = g_Config.m_EroQuiet || g_Config.m_EroReduceFlash ? 1.f : EroMotion::Enter(EroMotion::Now() - Market.m_Arrived.at(Key), .18f);
		Gr->SetColor(1, 1, 1, Fade);
		Gr->QuadsSetSubset(0, 0, 1, 1);
		IGraphics::CQuadItem Q(Box.Center().x, Box.Center().y, A.m_W * Scale, A.m_H * Scale);
		Gr->QuadsDraw(&Q, 1);
		Gr->QuadsEnd();
	};
	auto Caption = [&](CUIRect Area, const char *pLabel) {
		SLabelProperties Props;
		Props.m_MaxWidth = Area.w;
		Props.m_EllipsisAtEnd = true;
		G->Ui()->DoLabel(&Area, pLabel, 11, TEXTALIGN_MC, Props);
	};

	CUIRect Controls, Prev, Next;
	View.HSplitBottom(26, &View, &Controls);
	Controls.VSplitLeft(34, &Prev, &Controls);
	Controls.VSplitRight(34, &Controls, &Next);
	const int Cols = std::max(1, int(View.w / (94.f + Size * 30)));
	const int Rows = Ribbon ? 1 : std::max(1, int(View.h / (84.f + Size * 30)));
	const int Total = (int)M.m_vMatches.size();
	const int Step = Ribbon ? 1 : Cols;
	const int Limit = std::max(0, (Total - Rows * Cols + Step - 1) / Step);
	const bool Filtered = M.m_Favorites || !M.m_LastQuery.empty();
	int &Offset = Filtered ? M.m_FilterOffset : M.m_Offsets[M.m_Part][Ribbon];
	const bool Over = G->Ui()->MouseHovered(&View) && !G->Ui()->IsPopupOpen();
	const int DirStep = int(Button(G, s_aActions[4], Next, ">") || (Over && G->Input()->KeyPress(KEY_MOUSE_WHEEL_DOWN))) -
		int(Button(G, s_aActions[3], Prev, "<") || (Over && G->Input()->KeyPress(KEY_MOUSE_WHEEL_UP)));
	if(!Market.m_Scan && (M.m_Ready[Extra] || DirStep))
	{
		const int Old = std::clamp(Offset, 0, Limit);
		Offset = std::clamp(Old + DirStep, 0, Limit);
		M.m_Moved |= Old != Offset;
	}
	const int Begin = std::clamp(Offset, 0, Limit) * Step;
	char aStats[64];
	str_format(aStats, sizeof(aStats), "%d–%d / %d", Total ? Begin + 1 : 0, std::min(Total, Begin + Cols * Rows), Total);
	Text(G, Controls, aStats, 11, TEXTALIGN_MC);
	if(!Total)
		Caption(View, Localize("No results"));
	const float CW = View.w / Cols;
	const float CH = Ribbon ? std::min(View.h, CW * 1.15f) : View.h / Rows;
	for(int j = 0; j < Cols * Rows && Begin + j < Total; ++j)
	{
		const int I = M.m_vMatches[Begin + j];
		const auto &Source = Sources[I];
		const bool Active = Source.m_Path == Chosen;
		CUIRect Card{View.x + CW * (j % Cols), View.y + (Ribbon ? (View.h - CH) / 2 : CH * (j / Cols)), CW, CH};
		Card.Margin(2, &Card);
		const float Hover = EroBrowserStyle::Feedback(G->Ui(), &Source, Card);
		if(Active)
			Card.Draw(Theme.m_Accent, IGraphics::CORNER_ALL, 7);
		Card.Margin(1.4f, &Card);
		Card.Draw(EroThemes::Blend(Theme.m_Panel, Active ? Theme.m_Accent : Theme.m_Text, Active ? .15f : .035f + Hover * .09f), IGraphics::CORNER_ALL, 6);
		CUIRect Star, Label, Body = Card;
		Body.HSplitBottom(20, &Body, &Label);
		Body.HSplitTop(19, &Star, &Body);
		Star.VSplitRight(23, nullptr, &Star);
		const auto Key = StarKey(I);
		const bool Fav = M.m_Stars.count(Key) != 0;
		G->TextRender()->SetFontPreset(EFontPreset::ICON_FONT);
		const auto OldColor = G->TextRender()->GetTextColor();
		G->TextRender()->TextColor(Fav ? Theme.m_Accent : Theme.m_Text.WithAlpha(.55f));
		Text(G, Star, FontIcon::STAR, 11, TEXTALIGN_MC);
		G->TextRender()->TextColor(OldColor);
		G->TextRender()->SetFontPreset(EFontPreset::DEFAULT_FONT);
		if(G->Ui()->DoButtonLogic(&Source.m_Atlas, Fav, &Star, BUTTONFLAG_LEFT))
		{
			if(Fav)
				M.m_Stars.erase(Key);
			else
				M.m_Stars.insert(Key);
			std::string Data = "#\n";
			for(const auto &Id : M.m_Stars)
				Data += Id + "\n";
			if(!Store(S, M.m_Prefix + "stars", Data))
				Market.m_Status = "Save failed";
			M.m_FilterPart = -1;
		}
		Sprite(Source, Body);
		Label.VMargin(4, &Label);
		Caption(Label, Source.m_Title.c_str());
		if(!G->Ui()->MouseHovered(&Star) && G->Ui()->DoButtonLogic(&Source, Active, &Card, BUTTONFLAG_LEFT) && !M.m_Job)
		{
			Market.m_Failed.erase(Preview(Source, SpriteId).Key());
			Chosen = Source.m_Path;
		}
	}

	Right.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 6);
	Right.Margin(6, &Right);
	Right.HSplitTop(24, &Row, &Right);
	Caption(Row, Localize(Part.m_pLabel));
	Right.HSplitTop(std::min(Right.w * .72f, std::max(12.f, Right.h - (Mode == 0 ? 246.f : 134.f))), &Cell, &Right);
	auto Selected = std::find_if(Sources.begin(), Sources.end(), [&](const auto &Item) { return Item.m_Path == Chosen; });
	Right.HSplitTop(22, &Row, &Right);
	if(Tee)
	{
		const float D = std::min(Cell.w, Cell.h);
		const auto Center = Cell.Center();
		auto DrawPart = [&](int Id, int Slot, float X, float Y, float W, float H, bool Mirror = false) {
			auto It = std::find_if(Sources.begin(), Sources.end(), [&](const auto &Item){ return Item.m_Path == M.m_Selected[Slot]; });
			if(It == Sources.end()) return;
			const auto Atlas = Preview(*It, Id);
			Visible.insert(Atlas.Key());
			Market.RequestPreview(G, Atlas, false);
			auto Tex = Market.m_Textures.find(Atlas.Key());
			if(Tex == Market.m_Textures.end()) return;
			auto *Gr = G->Graphics();
			Gr->TextureSet(Tex->second);
			Gr->QuadsBegin();
			const auto &Tint = MIX_COLORS[Slot == 3 || Id != s_aTeeParts[Slot].m_Id ? 0 : M.m_Tints[Slot]];
			Gr->SetColor(Tint[0]/255.f, Tint[1]/255.f, Tint[2]/255.f, 1);
			Gr->QuadsSetSubset(Mirror ? 1.f : 0.f, 0, Mirror ? 0.f : 1.f, 1);
			IGraphics::CQuadItem Q(Center.x+D*X, Center.y+D*Y, D*W, D*H);
			Gr->QuadsDraw(&Q,1);
			Gr->QuadsEnd();
		};
		for(int Outline : {1,0})
		{
			DrawPart(SPRITE_TEE_BODY+Outline,0,0,-.05f,.8f,.8f);
			for(float Side : {-1.f,1.f})
				DrawPart(SPRITE_TEE_FOOT+Outline,1,Side*.18f,.27f,.43f,.215f);
			DrawPart(SPRITE_TEE_HAND+Outline,2,.32f,.09f,.22f,.22f);
		}
		for(float Side : {-1.f,1.f})
			DrawPart(SPRITE_TEE_EYE_NORMAL+M.m_Emotion,3,.06f+Side*.07f,-.1f,.18f,.18f,Side>0);
		if(Button(G, s_aActions[6], Row, Localize("Emotion")))
			M.m_Emotion = (M.m_Emotion + 1) % 6;
	}
	else if(Mode == 0)
	{
		const int Current = Part.m_Count > 1 ? M.m_PaintFrame % Part.m_Count : 0;
		auto &P = M.m_Paints[GamePaintSlot(M.m_Part, Current)];
		if(Selected != Sources.end())
			Sprite(*Selected, Cell, Current, M.m_Compare ? nullptr : &P);
		else
			Caption(Cell, Localize("Missing resource"));
		static CButtonContainer s_Compare, s_ResetSprite, s_Frame;
		CUIRect Toggle, Reset;
		Row.VSplitRight(27, &Toggle, &Reset);
		if(Part.m_Count > 1)
		{
			CUIRect F;
			Toggle.VSplitRight(36, &Toggle, &F);
			char aFrame[12];
			str_format(aFrame, sizeof(aFrame), "%d/%d", Current + 1, Part.m_Count);
			if(Button(G, s_Frame, F, aFrame))
				M.m_PaintFrame = (Current + 1) % Part.m_Count;
		}
		if(Button(G, s_Compare, Toggle, Localize(M.m_Compare ? "Before" : "After"), M.m_Compare))
			M.m_Compare = !M.m_Compare;
		if(Button(G, s_ResetSprite, Reset, "", false, FontIcon::ARROW_ROTATE_LEFT) && !M.m_Job)
		{
			P = {};
			M.m_Compare = false;
		}
		auto PaintRail = [&](const char *pName, int &Value, int Min, int Max) {
			CUIRect Label, Track;
			Right.HSplitTop(13, &Label, &Right);
			Right.HSplitTop(13, &Track, &Right);
			char aValue[24];
			if(Value < 0)
				str_copy(aValue, Localize("Off"));
			else
				str_format(aValue, sizeof(aValue), "%d%s", Value, Min < 0 ? "°" : "%");
			Label.VSplitRight(35, &Label, &Row);
			Caption(Label, pName);
			Caption(Row, aValue);
			if(G->Ui()->MouseHovered(&Track) && !M.m_Job)
			{
				G->Ui()->SetHotItem(&Value);
				if(G->Ui()->MouseButtonClicked(0))
					G->Ui()->SetActiveItem(&Value);
			}
			if(G->Ui()->CheckActiveItem(&Value))
			{
				if(!G->Ui()->MouseButton(0) || M.m_Job)
					G->Ui()->SetActiveItem(nullptr);
				else
				{
					Value = Min + round_to_int((Max - Min) * std::clamp((G->Ui()->MouseX() - Track.x - 5.f) / std::max(1.f, Track.w - 10.f), 0.f, 1.f));
					M.m_Compare = false;
				}
			}
			Track.VMargin(5, &Track);
			EroBrowserStyle::SettingsRail(Track, float(Value - Min) / (Max - Min), G->Ui()->MouseHovered(&Track));
		};
		PaintRail(Localize("Hue"), P.m_Hue, -1, 360);
		PaintRail(Localize("Opacity"), P.m_Opacity, 0, 100);
		PaintRail(Localize("Brightness"), P.m_Light, 0, 200);
		PaintRail(Localize("Saturation"), P.m_Saturation, 0, 200);
	}
	else if(Selected != Sources.end())
	{
		Sprite(*Selected, Cell);
		Caption(Row, Selected->m_Title.c_str());
	}
	else
		Caption(Row, Localize("Missing resource"));
	Right.HSplitBottom(28, &Right, &Row);
	if(Button(G, s_aActions[1], Row, Localize("Reset"), false, FontIcon::ARROW_ROTATE_LEFT) && !M.m_Job)
	{
		M.m_Selected = {};
		M.m_Tints = {};
		M.m_Paints = {};
		M.m_Compare = false;
		Apply("default", "");
	}
	Right.HSplitBottom(30, &Right, &Row);
	if(Button(G, s_aActions[0], Row, Localize(Tee ? "Export PNG" : "Save and apply"), true) && !M.m_Job)
	{
		M.m_Job = std::make_shared<CMixJob>(S, Particles, M.m_Selected);
		M.m_Job->m_Tee = Tee;
		M.m_Job->m_Tints = M.m_Tints;
		M.m_Job->m_Paints = M.m_Paints;
		G->Engine()->AddJob(M.m_Job);
	}
	Right.HSplitTop(24, &Row, &Right);
	M.m_Name.SetEmptyText(Localize("Set name"));
	G->Ui()->DoEditBox(&M.m_Name, &Row, 12, IGraphics::CORNER_ALL, {}, &SECONDARY);
	Right.HSplitTop(26, &Row, &Right);
	if(Button(G, s_aActions[5], Row, Localize("Rename"), false, FontIcon::PENCIL))
	{
		const std::string Name = M.m_Name.GetString();
		if(ValidTitle(Name) && Store(S, NamePath(M.m_Slot), Name))
		{
			M.m_aNames[M.m_Slot] = Name;
			Market.m_Status = "Saved";
		}
		else
			Market.m_Status = "Save failed";
	}
	// Keep recently used atlases across category switches, with a bounded GPU working set.
	while(Market.m_Textures.size() > std::max<size_t>(32, Visible.size()))
	{
		auto Victim = Market.m_Arrived.end();
		for(auto It = Market.m_Arrived.begin(); It != Market.m_Arrived.end(); ++It)
			if(!Visible.count(It->first) && (Victim == Market.m_Arrived.end() || It->second < Victim->second))
				Victim = It;
		if(Victim == Market.m_Arrived.end())
			break;
		auto It = Market.m_Textures.find(Victim->first);
		G->Graphics()->UnloadTexture(&It->second);
		Market.m_Textures.erase(It);
		Market.m_Arrived.erase(Victim);
	}
}
