namespace F = EroFinish;
static CLineInputBuffered<96> Query;
static bool OnlyFav = false, Fast = false, Preview = false, Confirm = false;
static int Level = 0, Number = 0;
static std::string Chosen;
if(!F::Scanned && !F::Worker && F::Queue.empty())
	F::Push(F::SCAN);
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
	Number = 0;
auto Actions = Line(Body, 21);
Actions.VSplitLeft(Body.w / 3, &A, &Actions);
if(Action(1, A, Localize("Favorites"), OnlyFav))
{
	OnlyFav = !OnlyFav;
	Number = 0;
}
Actions.VSplitLeft(Body.w / 3, &A, &Actions);
if(Action(2, A, Localize(Fast ? "Fastest" : "Map")))
{
	Fast = !Fast;
	Number = 0;
}
static std::vector<std::string> Categories;
static F::CatalogPtr Previous;
if(Previous != F::Catalog)
{
	Previous = F::Catalog;
	Level = 0;
	Number = 0;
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
	Number = 0;
}
static std::vector<const F::CResult *> Results;
static unsigned Version = ~0u;
static int Filter = -1;
static std::string LastQuery;
int Key = Level * 4 + OnlyFav * 2 + Fast;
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
	if(Fast)
		std::stable_sort(Results.begin(), Results.end(), [](auto L, auto R) { return L->m_Time < R->m_Time; });
	else
		std::stable_sort(Results.begin(), Results.end(), [](auto L, auto R) { return str_comp_nocase(L->m_Map, R->m_Map) < 0; });
}
int Pages = std::max(1, (int(Results.size()) + 3) / 4);
Number = std::clamp(Number, 0, Pages - 1);
auto Nav = Line(Body, 18);
Nav.VSplitLeft(32, &A, &Nav);
if(Action(4, A, "<"))
	Number = std::max(0, Number - 1);
Nav.VSplitRight(32, &Nav, &A);
if(Action(5, A, ">"))
	Number = std::min(Pages - 1, Number + 1);
char PageText[80];
str_format(PageText, sizeof(PageText), "%d / %d   ·   %d", Number + 1, Pages, int(Results.size()));
Ui()->DoLabel(&Nav, PageText, 11, TEXTALIGN_MC);
auto Draw = [&](const F::CResult &R, CUIRect Rect) {
	Rect.Draw(Back, IGraphics::CORNER_ALL, 4);
	for(auto &T : F::Cache)
		if(T.m_Id == R.m_Id)
		{
			Graphics()->TextureSet(T.m_Texture);
			Graphics()->QuadsBegin();
			IGraphics::CQuadItem Q(Rect.x, Rect.y, Rect.w, Rect.h);
			Graphics()->QuadsDrawTL(&Q, 1);
			Graphics()->QuadsEnd();
			Graphics()->TextureClear();
			return;
		}
	if(!F::Worker && F::Queue.empty() && F::Status != "Card operation failed")
		F::Push(F::LOAD, R);
	Ui()->DoLabel(&Rect, R.m_Map, 12, TEXTALIGN_MC);
};
auto First = 4 * Number;
const F::CResult *SelectedCard = nullptr;
for(int i = First; i < std::min(First + 4, int(Results.size())); i++)
	if(Results[i]->m_Id == Chosen)
		SelectedCard = Results[i];
if(!SelectedCard && !Results.empty())
{
	SelectedCard = Results[First];
	Chosen = SelectedCard->m_Id;
	Confirm = false;
}
if(SelectedCard)
{
	if(Preview)
	{
		auto Box = Line(Body, Body.w / 3);
		Draw(*SelectedCard, Box);
		MapLine(*SelectedCard);
	}
	else
	{
		CUIRect Row;
		for(int j = 0; j < 4 && First + j < int(Results.size()); j++)
		{
			auto &R = *Results[First + j];
			if(j % 2 == 0)
				Row = Line(Body, Body.w / 6);
			Row.VSplitLeft(Body.w / 2, &A, &Row);
			if(Action(6 + j, A, nullptr, R.m_Id == Chosen))
			{
				Chosen = R.m_Id;
				SelectedCard = &R;
				Confirm = false;
			}
			A.Margin(3, &A);
			Draw(R, A);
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
Ui()->DoLabel(&Message, Localize(F::Status.empty() ? (Results.empty() ? "No cards" : "Victory cards") : F::Status.c_str()), 11, TEXTALIGN_MC);
Scroll.AddRect(CUIRect{MainView.x, MainView.y, Body.w, Body.y - MainView.y + 12});
