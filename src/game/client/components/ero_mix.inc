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
		const std::string Base = Index && !m_ExtrasBase.empty() ? m_ExtrasBase : g_pData->m_aImages[Image].m_pFilename;
		if(!Load(Base, Output, Cols, Rows))
			return false;
		std::map<std::string, std::vector<int>> Sources;
		for(int i = 0; i < Count; ++i)
		{
			const auto &Path = m_Selection[Index ? std::size(s_aParticleParts) - 1 : i];
			if(!Path.empty() && Path != Base)
				for(int j = 0; j < pParts[i].m_Count; ++j)
					Sources[Path].push_back(pParts[i].m_Id + j);
		}
		for(const auto &[Path, Ids] : Sources)
		{
			if(State() == STATE_ABORTED)
				return false;
			CImageInfo Source;
			if(!Load(Path, Source, Cols, Rows))
				return false;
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
					ResizeImage(Crop, S.m_W * DX, S.m_H * DY);
				Output.CopyRectFrom(Crop, 0, 0, Crop.m_Width, Crop.m_Height, S.m_X * DX, S.m_Y * DY);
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
		if(!m_Particles)
			m_Valid = Compose(0, IMAGE_GAME, s_aGameParts, std::size(s_aGameParts));
		else
			m_Valid = Compose(0, IMAGE_PARTICLES, s_aParticleParts, std::size(s_aParticleParts) - 1) &&
				Compose(1, IMAGE_EXTRAS, &s_aParticleParts[std::size(s_aParticleParts) - 1], 1);
	}

public:
	CMixSelection m_Selection;
	bool m_Valid = false;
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

struct CMixer
{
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
CMixer s_aMixers[2];

void RenderMixer(CGameClient *G, CUIRect View, bool Particles, int Size, bool Ribbon)
{
	auto &M = s_aMixers[Particles];
	auto *S = G->Storage();
	const int Kind = Particles ? PARTICLES : GAME;
	const auto *pParts = Particles ? s_aParticleParts : s_aGameParts;
	const int Count = Particles ? std::size(s_aParticleParts) : std::size(s_aGameParts);
	const std::string Dir = std::string(CATEGORIES[Kind].m_pDir) + "/";
	const auto NamePath = [&](int I) { return M.m_Prefix + std::to_string(I) + ".name"; };
	const auto ValidTitle = [](const std::string &Title) {
		return Title.size() < 48 && str_utf8_check(Title.c_str()) && *str_utf8_skip_whitespaces(Title.c_str()) &&
			Title.find_first_of("\r\n\t") == std::string::npos;
	};
	const bool First = M.m_Prefix.empty();
	if(First)
	{
		M.m_Prefix = Particles ? "ero-market/particles-" : "ero-market/game-";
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
		M.m_vSources.emplace_back("", Localize("Default"), Particles ? "particles.png" : "game.png",
			"default standard original stock классика стандарт оригинал дефолт", pParts[0].m_Id);
		std::set<std::string> Seen;
		for(const auto &[Key, A] : Market.m_Library)
			if(A.m_Kind == Kind && Market.m_Installed.count(Key) && Seen.insert(A.Path()).second)
				M.m_vSources.emplace_back(A.Path(), A.m_Name, A.Path(), A.m_Author + " " + A.m_Tags + (A.m_Local ? " local местный" : " market teedata"), pParts[0].m_Id);
		if(Particles)
		{
			const auto Base = "assets/extras/" + OriginalExtras(S) + ".png";
			M.m_vExtras.emplace_back("", Localize("Original"), S->FileExists(Base.c_str(), IStorage::TYPE_ALL) ? Base : "extras.png",
				"default original стандарт оригинал", SPRITE_PART_SPARKLE);
			S->ListDirectory(IStorage::TYPE_ALL, "assets/extras", [](const char *pName, int IsDir, int, void *pUser) {
				auto &Sources = static_cast<CMixer *>(pUser)->m_vExtras;
				if(!IsDir && str_valid_filename(pName) && str_endswith(pName, ".png") && Sources.size() < 1024)
				{
					const auto Path = std::string("assets/extras/") + pName;
					Sources.emplace_back(Path, std::string(pName, str_length(pName) - 4), Path, "extras", SPRITE_PART_SPARKLE);
				}
				return 0;
			}, &M);
		}
	}
	auto SlotPath = [&](int Slot) { return std::string("ero-market/") + (Particles ? "particles-" : "game-") + std::to_string(Slot) + ".mix"; };
	auto Apply = [&](const std::string &Name, const std::string &Extras) {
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
				aNames[i] = "mix_" + Digest(Bytes.data(), Bytes.size());
				const std::string Path = (i ? "assets/extras/" : Dir) + aNames[i] + ".png";
				if(i)
					S->CreateFolder("assets/extras", IStorage::TYPE_SAVE);
				Ok = S->FileExists(Path.c_str(), IStorage::TYPE_ALL) ? Read(S, Path, MAX_FILE) == Bytes : Store(S, Path, Bytes);
			}
			std::string Recipe = aNames[0] + "\n" + aNames[1] + "\n";
			for(const auto &Path : Job->m_Selection)
				Recipe += Path + "\n";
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
	static CScrollRegion s_aScroll[2];
	auto &Scroll = s_aScroll[Particles];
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
		if(Particles)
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
		for(const auto &Rank : aRanks)
			M.m_vMatches.insert(M.m_vMatches.end(), Rank.begin(), Rank.end());
	}

	std::set<std::string> Visible;
	auto Sprite = [&](const CMixSource &Source, CUIRect Box) {
		const auto &Atlas = Source.m_Atlas;
		const auto Key = Atlas.Key();
		Visible.insert(Key);
		Market.RequestPreview(G, Atlas, false);
		auto It = Market.m_Textures.find(Key);
		if(It == Market.m_Textures.end())
		{
			Text(G, Box, Market.m_Failed.count(Key) ? "!" : "…", 14, TEXTALIGN_MC);
			return;
		}
		const int Frame = g_Config.m_EroTransitions && !g_Config.m_EroReduceFlash && Part.m_Count > 1 ?
			int(std::fmod(EroMotion::Now() * 3, double(Part.m_Count))) : 0;
		const auto &A = g_pData->m_aSprites[Part.m_Id + Frame];
		const float W = A.m_pSet->m_Gridx, H = A.m_pSet->m_Gridy;
		const float Scale = std::min(Box.w / A.m_W, Box.h / A.m_H) * .82f;
		auto *Gr = G->Graphics();
		Gr->TextureSet(It->second);
		Gr->QuadsBegin();
		const float Fade = g_Config.m_EroQuiet || g_Config.m_EroReduceFlash ? 1.f : EroMotion::Enter(EroMotion::Now() - Market.m_Arrived.at(Key), .18f);
		Gr->SetColor(1, 1, 1, Fade);
		Gr->QuadsSetSubset(A.m_X / W, A.m_Y / H, (A.m_X + A.m_W) / W, (A.m_Y + A.m_H) / H);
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
	if(!Market.m_Scan)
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
			Market.m_Failed.erase(Source.m_Atlas.Key());
			Chosen = Source.m_Path;
		}
	}

	Right.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 6);
	Right.Margin(6, &Right);
	Right.HSplitTop(24, &Row, &Right);
	Caption(Row, Localize(Part.m_pLabel));
	Right.HSplitTop(std::min(Right.w * .72f, Right.h * .36f), &Cell, &Right);
	auto Selected = std::find_if(Sources.begin(), Sources.end(), [&](const auto &Item) { return Item.m_Path == Chosen; });
	Right.HSplitTop(22, &Row, &Right);
	if(Selected != Sources.end())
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
		Apply("default", "");
	}
	Right.HSplitBottom(30, &Right, &Row);
	if(Button(G, s_aActions[0], Row, Localize("Save and apply"), true) && !M.m_Job)
	{
		M.m_Job = std::make_shared<CMixJob>(S, Particles, M.m_Selected);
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
