namespace F = EroFinish;
static CLineInputBuffered<96> Query;
static bool OnlyFav = false, Preview = false, Confirm = false;
static int Level = 0, Sort = 0;
static CScrollRegion Grid;
static std::string Chosen;
if(!F::Scanned && !F::Worker && F::Queue.empty())
	F::Push(F::SCAN);
static CButtonContainer Modes[3];
const char *Labels[] = {Localize("First finish"), Localize("Personal best"), Localize("All finishes")};
Choices(Body, Modes, Labels, 3, g_Config.m_EroFinishSave, 3);
if(Action(18, Line(Body, 23), Localize("Auto-copy PNG"), g_Config.m_EroFinishCopy))
	g_Config.m_EroFinishCopy ^= 1;
auto Search = Line(Body, 22);
CUIRect A;
static CLineInputBuffered<256> Profile;
static int PreviewIndex = 0;
auto Link = Line(Body, 22);
Link.VSplitRight(105, &Link, &A);
Profile.SetEmptyText(Localize("Nickname or KoG profile link"));
if(F::Import && F::Import->Done() && !F::Import->m_Stop && !F::Import->m_Error.empty())
{
	F::Status = Localize(F::Import->m_Error.c_str()) + F::Import->m_Detail;
	F::Import.reset();
	F::Saving = false;
}
Ui()->DoEditBox(&Profile, &Link, 11, IGraphics::CORNER_ALL, {}, &Card);
if(Action(14, A, Localize(F::Import ? "Cancel" : "Import KoG")))
{
	if(F::Import)
	{
		F::Import->m_Stop = true;
		if(F::Import->Done())
			F::Import.reset();
		F::Status = "";
		F::Saving = false;
	}
	else if(F::Scanned)
	{
		F::Status.clear();
		F::Import = std::make_shared<F::CSync>();
		F::Import->m_Link = Profile.GetString();
		F::Import->m_S = Storage();
		F::Import->m_Catalog = F::Catalog;
		GameClient()->Engine()->AddJob(F::Import);
		F::Index = 0;
		F::Saved = 0;
		F::Errors = 0;
		PreviewIndex = 0;
	}
}
if(F::Import && F::Import->m_Stop && F::Import->Done())
	F::Import.reset();
auto Metadata = [](const F::CResult &R) -> const F::CMapInfo * {
	if(!R.m_ExportMap.m_Category.empty())
		return &R.m_ExportMap;
	if(!F::Catalog || !R.m_Id.starts_with("kog-"))
		return nullptr;
	auto It = F::Catalog->m_Maps.find(R.m_Map);
	return It == F::Catalog->m_Maps.end() ? nullptr : &It->second;
};
auto MapLine = [&](const F::CResult &R) {
	if(auto M = Metadata(R))
	{
		auto B = Line(Body, 16);
		auto Text = M->m_Category + " · " + std::to_string(M->m_Stars) + " ★ · " + Localize(!R.m_ExportMap.m_Category.empty() ? "Cost at export" : (F::Catalog && F::Catalog->Fresh() ? "Catalog cost" : "Cached cost")) + " " + std::to_string(M->m_Cost) + " · " + M->m_Author;
		FitLabel(B, Text.c_str(), 11, TEXTALIGN_MC);
	}
};
if(F::Import)
{
	auto &J = *F::Import;
	if(J.Done() && !J.m_Stop && J.m_Error.empty() && J.m_Catalog != F::Catalog)
	{
		F::Catalog = J.m_Catalog;
		++F::Revision;
	}
	auto Info = Line(Body, 21);
	std::string Caption;
	if(!J.Done())
		Caption = std::to_string(J.m_Progress.load()) + "%";
	else if(!J.m_Error.empty())
		Caption = Localize(J.m_Error.c_str());
	else if(F::Saving)
		Caption = std::to_string(F::Index) + " / " + std::to_string(J.m_Items.size());
	else if(J.m_Items.empty())
		Caption = Localize("No new finishes");
	else
	{
		const auto &R = J.m_Items[PreviewIndex];
		Caption = std::string(R.m_Name) + " · " + R.m_Map + " · " + R.Title() + "  " + R.m_Date;
		MapLine(R);
		auto ButtonsRow = Line(Body, 21);
		ButtonsRow.VSplitLeft(32, &A, &ButtonsRow);
		if(Action(15, A, "<"))
			PreviewIndex = std::max(0, PreviewIndex - 1);
		ButtonsRow.VSplitLeft(32, &A, &ButtonsRow);
		if(Action(16, A, ">"))
			PreviewIndex = std::min(int(J.m_Items.size()) - 1, PreviewIndex + 1);
		std::string SaveLabel = std::string(Localize("Save")) + "  " + std::to_string(J.m_Items.size()) + "  ·  " + Localize("Duplicates") + ": " + std::to_string(J.m_Skipped);
		if(Action(17, ButtonsRow, SaveLabel.c_str()))
			F::Saving = true;
	}
	FitLabel(Info, Caption.c_str(), 11, TEXTALIGN_MC);
	if(J.Done() && J.m_Error.empty() && (!J.m_Catalog || !J.m_Catalog->Fresh() || J.m_Missing))
	{
		auto Warning = Line(Body, 16);
		FitLabel(Warning, Localize(!J.m_Catalog ? "Catalog unavailable" : !J.m_Catalog->Fresh() ? "Using cached KoG catalog" :
													  "Some maps have no catalog entry"),
			11, TEXTALIGN_MC);
	}
}
Search.VSplitRight(90, &Search, &A);
if(Action(0, A, Localize("Open folder")))
{
	char Path[IO_MAX_PATH_LENGTH];
	Storage()->GetCompletePath(IStorage::TYPE_SAVE, "finish-cards", Path, sizeof(Path));
	Client()->ViewFile(Path);
}
Query.SetEmptyText(Localize("Map or player"));
if(Ui()->DoEditBox(&Query, &Search, 12, IGraphics::CORNER_ALL, {}, &Card))
	Grid.Reset();
auto Actions = Line(Body, 21);
Actions.VSplitLeft(Body.w / 3, &A, &Actions);
if(Action(1, A, Localize("Favorites"), OnlyFav))
{
	OnlyFav = !OnlyFav;
	Grid.Reset();
}
Actions.VSplitLeft(Body.w / 3, &A, &Actions);
if(Action(2, A, Localize(Sort == 0 ? "Newest first" : Sort == 1 ? "Fastest" : "Map")))
{
	Sort = (Sort + 1) % 3;
	Grid.Reset();
}
static std::vector<std::string> Categories;
static F::CatalogPtr Previous;
if(Previous != F::Catalog)
{
	Previous = F::Catalog;
	Level = 0;
	Grid.Reset();
	Categories.clear();
	if(Previous)
		for(auto &[Name, Map] : Previous->m_Maps)
			if(std::find(Categories.begin(), Categories.end(), Map.m_Category) == Categories.end())
				Categories.push_back(Map.m_Category);
}
static unsigned CategoryVersion = ~0u;
if(CategoryVersion != F::Revision)
{
	CategoryVersion = F::Revision;
	for(auto &Item : F::Items)
		if(!Item.m_Category.empty() && std::find(Categories.begin(), Categories.end(), Item.m_Category) == Categories.end())
			Categories.push_back(Item.m_Category);
}
auto LevelText = Level > 10 ? Categories[Level - 11] : Level ? std::to_string(Level) + " ★" :
							       std::string(Localize("All difficulties"));
if(Action(3, Actions, LevelText.c_str()))
{
	Level = (Level + 1) % (11 + int(Categories.size()));
	Grid.Reset();
}
static std::vector<const F::CResult *> Results;
static unsigned Version = ~0u;
static int Filter = -1;
static std::string LastQuery;
int Key = Level * 6 + OnlyFav * 3 + Sort;
if(Version != F::Revision || Key != Filter || LastQuery != Query.GetString())
{
	Version = F::Revision;
	Filter = Key;
	LastQuery = Query.GetString();
	Results.clear();
	for(auto &R : F::Items)
	{
		auto M = Metadata(R);
		bool Match = !Level || (Level > 10 ? (M && M->m_Category == Categories[Level - 11]) : (M ? M->m_Stars : R.m_Stars) == Level);
		if((!OnlyFav || R.m_Fav) && Match && (!Query.GetString()[0] || str_utf8_find_nocase(R.m_Name, Query.GetString()) || str_utf8_find_nocase(R.m_Map, Query.GetString())))
			Results.push_back(&R);
	}
	if(Sort == 1)
		std::stable_sort(Results.begin(), Results.end(), [](auto L, auto R) { return L->m_Time < R->m_Time; });
	else if(Sort == 2)
		std::stable_sort(Results.begin(), Results.end(), [](auto L, auto R) { return str_comp_nocase(L->m_Map, R->m_Map) < 0; });
	else
		std::stable_sort(Results.begin(), Results.end(), [](auto L, auto R) {
			return L->m_Date == R->m_Date ? L->m_Id > R->m_Id : L->m_Date > R->m_Date;
		});
}
auto Draw = [&](const F::CResult &R, CUIRect Rect) {
	Rect.Draw(Back, IGraphics::CORNER_ALL, 4);
	for(auto &T : F::Cache)
		if(Preview ? T.m_Id == "full-" + R.m_Id : T.m_Id == R.m_Id)
		{
			Graphics()->TextureSet(T.m_Texture);
			Graphics()->QuadsBegin();
			IGraphics::CQuadItem Q(Rect.x, Rect.y, Rect.w, Rect.h);
			Graphics()->QuadsDrawTL(&Q, 1);
			Graphics()->QuadsEnd();
			Graphics()->TextureClear();
			return;
		}
	if((!F::Worker || F::Worker->m_Op == F::REFRESH) && F::Queue.empty() && F::Status != "Card operation failed")
		F::Push(Preview ? F::FULL : F::LOAD, R);
	Ui()->DoLabel(&Rect, R.m_Map, 12, TEXTALIGN_MC);
};
const F::CResult *SelectedCard = nullptr;
for(auto R : Results)
	if(R->m_Id == Chosen)
	{
		SelectedCard = R;
		break;
	}
if(!SelectedCard)
{
	Confirm = Preview = false;
	if(!Results.empty())
	{
		SelectedCard = Results.front();
		Chosen = SelectedCard->m_Id;
	}
}
if(SelectedCard)
{
	const float Room = std::max(40.f, Bounds.y + Bounds.h - Body.y - 52);
	if(Preview)
	{
		const float Width = std::min(Body.w, std::max(1.f, Room - 24) * 3);
		auto Box = Line(Body, Width / 3);
		Box.VMargin((Box.w - Width) * .5f, &Box);
		Draw(*SelectedCard, Box);
		MapLine(*SelectedCard);
	}
	else
	{
		auto Area = Line(Body, Room);
		const float Top = Area.y;
		auto Style = EroBrowserStyle::ScrollStyle();
		Style.m_ScrollbarThickness = 8;
		Style.m_ScrollbarMargin = 2;
		Style.m_ScrollUnit = 55;
		Grid.Begin(&Area, &Style);
		const int Columns = Area.w >= 730 ? 3 : Area.w >= 462 ? 2 : 1;
		const float Width = Area.w / Columns, Height = (Width - 6) / 3 + 6;
		const int Rows = (int(Results.size()) + Columns - 1) / Columns;
		Grid.AddRect({Area.x, Area.y, Area.w, Height * Rows});
		const int First = std::max(0, int((Top - Area.y) / Height)) * Columns;
		const F::CResult *Clicked = nullptr;
		for(int I = First; I < int(Results.size()); ++I)
		{
			CUIRect Box{Area.x + Width * (I % Columns), Area.y + Height * (I / Columns), Width, Height};
			if(Box.y >= Top + Room)
				break;
			if(Grid.RectClipped(Box))
				continue;
			auto &Entry = *Results[I];
			Box.Margin(2, &Box);
			if(Entry.m_Id == Chosen || Ui()->MouseHovered(&Box))
				Box.Draw(Highlight.WithAlpha(.65f), IGraphics::CORNER_ALL, 5);
			if(Ui()->DoButtonLogic(&Entry, 0, &Box, BUTTONFLAG_LEFT))
				Clicked = &Entry;
			Box.Margin(1, &Box);
			Draw(Entry, Box);
		}
		Grid.End();
		if(Clicked)
		{
			SelectedCard = Clicked;
			Chosen = Clicked->m_Id;
			Preview = true;
			Confirm = false;
		}
	}
	auto &R = *SelectedCard;
	auto Tools = Line(Body, 23);
	Tools.VSplitLeft(Body.w / 4, &A, &Tools);
	if(Action(10, A, Localize(Preview ? "Back" : "Preview")))
		Preview = !Preview;
	Tools.VSplitLeft(Body.w / 4, &A, &Tools);
	if(Action(11, A, Localize("Favorites"), R.m_Fav))
		F::Push(F::STAR, R);
	Tools.VSplitLeft(Body.w / 4, &A, &Tools);
	if(Action(12, A, Localize("Copy")))
		F::Push(F::COPY, R);
	if(Action(13, Tools, Localize(Confirm ? "Confirm" : "Delete"), Confirm))
	{
		if(Confirm)
		{
			F::Push(F::REMOVE, R);
			Preview = false;
		}
		Confirm = !Confirm;
	}
}
auto Message = Line(Body, 17);

char Footer[256];
str_format(Footer, sizeof(Footer), "%s  ·  %d", Localize(F::Status.empty() ? (Results.empty() ? "No cards" : "Victory cards") : F::Status.c_str()), int(Results.size()));
FitLabel(Message, Footer, 11, TEXTALIGN_MC);
