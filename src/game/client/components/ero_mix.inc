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
		if(m_Save && (!Index || !Sources.empty()))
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
	bool m_Save, m_Valid = false;
	CImageInfo m_aAtlas[2];
	std::string m_aData[2];
	CMixJob(IStorage *pStorage, bool Particles, const CMixSelection &Selection, bool Save) :
		m_pStorage(pStorage), m_Particles(Particles), m_Selection(Selection), m_Save(Save)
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

struct CMixer
{
	int m_Part = 0, m_Slot = 0;
	unsigned m_Revision = ~0u;
	CMixSelection m_Selected{};
	std::vector<std::pair<std::string, std::string>> m_vSources, m_vExtras;
	std::shared_ptr<CMixJob> m_Job;
	IGraphics::CTextureHandle m_aTexture[2];
	bool m_Dirty = true;
	void Clear(CGameClient *G)
	{
		if(m_Job)
			m_Job->Abort();
		m_Job.reset();
		for(auto &Texture : m_aTexture)
			if(Texture.IsValid())
				G->Graphics()->UnloadTexture(&Texture);
		m_Dirty = true;
	}
};
CMixer s_aMixers[2];

void RenderMixer(CGameClient *G, CUIRect View, bool Particles)
{
	auto &M = s_aMixers[Particles];
	auto *S = G->Storage();
	const int Kind = Particles ? PARTICLES : GAME;
	const auto *pParts = Particles ? s_aParticleParts : s_aGameParts;
	const int Count = Particles ? std::size(s_aParticleParts) : std::size(s_aGameParts);
	const std::string Dir = std::string(CATEGORIES[Kind].m_pDir) + "/";
	if(M.m_Revision != Market.m_Revision)
	{
		M.m_Revision = Market.m_Revision;
		M.m_vSources = {{"", Localize("Default")}};
		for(const auto &[Key, A] : Market.m_Library)
			if(A.m_Kind == Kind && Market.m_Installed.count(Key))
				M.m_vSources.emplace_back(A.Path(), A.m_Name);
		M.m_vExtras = {{"", Localize("Original")}};
		if(Particles)
			S->ListDirectory(IStorage::TYPE_ALL, "assets/extras", [](const char *pName, int IsDir, int, void *pUser) {
				auto &Sources = static_cast<CMixer *>(pUser)->m_vExtras;
				if(!IsDir && str_valid_filename(pName) && str_endswith(pName, ".png") && Sources.size() < 1024)
					Sources.emplace_back(std::string("assets/extras/") + pName, pName);
				return 0;
			}, &M);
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
	auto Start = [&](bool Save) {
		if(M.m_Job)
			M.m_Job->Abort();
		M.m_Job = std::make_shared<CMixJob>(S, Particles, M.m_Selected, Save);
		G->Engine()->AddJob(M.m_Job);
		M.m_Dirty = false;
	};
	if(M.m_Job && M.m_Job->State() == IJob::STATE_DONE)
	{
		auto Job = std::move(M.m_Job);
		bool Ok = Job->m_Valid;
		if(Ok && Job->m_Save)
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
		for(int i = 0; i < (Particles ? 2 : 1); ++i)
		{
			if(M.m_aTexture[i].IsValid())
				G->Graphics()->UnloadTexture(&M.m_aTexture[i]);
			if(Ok)
				M.m_aTexture[i] = G->Graphics()->LoadTextureRawMove(Job->m_aAtlas[i], 0, "Market mix");
		}
	}
	if(M.m_Dirty)
		Start(false);
	const auto Theme = EroBrowserStyle::Palette();
	CUIRect Row, Cell, Left, Right;
	static CButtonContainer s_aSlots[4], s_aParts[24], s_aActions[4], s_aCycle[2];
	View.HSplitTop(28, &Row, &View);
	for(int i = 0; i < 4; ++i)
	{
		Row.VSplitLeft(View.w / 4, &Cell, &Row);
		char aTitle[64];
		str_format(aTitle, sizeof(aTitle), "%s %d", Localize("Set"), i + 1);
		if(Button(G, s_aSlots[i], Cell, aTitle, M.m_Slot == i) && !(M.m_Job && M.m_Job->m_Save))
		{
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
				const auto &Sources = pParts[j].m_Id == SPRITE_PART_SPARKLE ? M.m_vExtras : M.m_vSources;
				for(const auto &Source : Sources)
					if(Source.first == Path)
						M.m_Selected[j] = Path;
			}
			auto Valid = [&](const std::string &N, const std::string &Folder) {
				return N.size() == 36 && N.starts_with("mix_") && str_valid_filename(N.c_str()) && S->FileExists((Folder + N + ".png").c_str(), IStorage::TYPE_SAVE);
			};
			if(Valid(Name, Dir) && (Extras.empty() || Valid(Extras, "assets/extras/")))
				Apply(Name, Extras);
			Market.m_Status = Name.empty() ? "Empty set" : "Set selected";
			Start(false);
		}
	}
	View.HSplitTop(5, nullptr, &View);
	View.VSplitLeft(std::min(165.f, View.w * .36f), &Left, &Right);
	Right.VSplitLeft(6, nullptr, &Right);
	Left.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 6);
	Left.Margin(4, &Left);
	static CScrollRegion s_aScroll[2];
	auto &Scroll = s_aScroll[Particles];
	const auto Style = EroBrowserStyle::ScrollStyle();
	Scroll.Begin(&Left, &Style);
	for(int i = 0; i < Count; ++i)
	{
		Left.HSplitTop(24, &Cell, &Left);
		if(Scroll.AddRect(Cell))
			if(Button(G, s_aParts[i], Cell, Localize(pParts[i].m_pLabel), i == M.m_Part))
				M.m_Part = i;
	}
	Scroll.End();
	Right.Draw(Theme.m_Panel, IGraphics::CORNER_ALL, 6);
	Right.Margin(8, &Right);
	Right.HSplitBottom(30, &Right, &Row);
	Row.VSplitMid(&Cell, &Row, 4);
	if(Button(G, s_aActions[0], Cell, Localize("Save and apply"), true) && !M.m_Job)
		Start(true);
	if(Button(G, s_aActions[1], Row, Localize("Reset")) && !(M.m_Job && M.m_Job->m_Save))
	{
		M.m_Selected = {};
		Apply("default", "");
		Start(false);
	}
	const bool Extra = pParts[M.m_Part].m_Id == SPRITE_PART_SPARKLE;
	auto &Sources = Extra ? M.m_vExtras : M.m_vSources;
	auto &Chosen = M.m_Selected[M.m_Part];
	int Current = 0;
	for(size_t i = 0; i < Sources.size(); ++i)
		if(Sources[i].first == Chosen)
			Current = int(i);
	Right.HSplitTop(28, &Row, &Right);
	CUIRect Next;
	Row.VSplitLeft(32, &Cell, &Row);
	Row.VSplitRight(32, &Row, &Next);
	const int Step = int(Button(G, s_aCycle[1], Next, ">")) - int(Button(G, s_aCycle[0], Cell, "<"));
	if(Step && !(M.m_Job && M.m_Job->m_Save))
	{
		Current = (Current + Step + int(Sources.size())) % int(Sources.size());
		Chosen = Sources[Current].first;
		Start(false);
	}
	SLabelProperties Props;
	Props.m_MaxWidth = Row.w;
	Props.m_EllipsisAtEnd = true;
	G->Ui()->DoLabel(&Row, Sources[Current].second.c_str(), 12, TEXTALIGN_MC, Props);
	Right.HSplitBottom(24, &Right, &Row);
	Text(G, Row, M.m_Job ? Localize("Loading") : Localize(pParts[M.m_Part].m_pLabel), 12, TEXTALIGN_MC);
	auto DrawPart = [&](int Part, CUIRect Box) {
		const auto &P = pParts[Part];
		const auto Texture = M.m_aTexture[P.m_Id == SPRITE_PART_SPARKLE];
		if(!Texture.IsValid() || Box.h <= 0)
			return;
		const int Frame = g_Config.m_EroTransitions && !g_Config.m_EroReduceFlash ? int(std::fmod(EroMotion::Now() * 3, double(P.m_Count))) : 0;
		const auto &A = g_pData->m_aSprites[P.m_Id + Frame];
		const float W = A.m_pSet->m_Gridx, H = A.m_pSet->m_Gridy;
		const float Scale = std::min(Box.w / A.m_W, Box.h / A.m_H) * .78f;
		auto *Gr = G->Graphics();
		Gr->TextureSet(Texture);
		Gr->QuadsBegin();
		Gr->QuadsSetSubset(A.m_X / W, A.m_Y / H, (A.m_X + A.m_W) / W, (A.m_Y + A.m_H) / H);
		IGraphics::CQuadItem Q(Box.Center().x, Box.Center().y, A.m_W * Scale, A.m_H * Scale);
		Gr->QuadsDraw(&Q, 1);
		Gr->QuadsEnd();
	};
	CUIRect Strip;
	Right.HSplitBottom(std::min(54.f, Right.h * .25f), &Right, &Strip);
	DrawPart(M.m_Part, Right);
	const int N = Particles ? Count : 8;
	for(int i = 0; i < N; ++i)
	{
		Strip.VSplitLeft(Right.w / N, &Cell, &Strip);
		DrawPart(i, Cell);
	}
}
