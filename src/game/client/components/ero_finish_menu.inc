namespace F = EroFinish;
static CLineInputBuffered<96> Query;
static bool OnlyFav = false, Preview = false;
static int Level = 0, Sort = 0;
static CScrollRegion Grid;
static std::string Chosen;
if(!F::Scanned && !F::Worker && F::Queue.empty())
	F::Push(F::SCAN);
static CUi::SDropDownState SaveMode;
static CScrollRegion SaveScroll;
SaveMode.m_SelectionPopupContext.m_pScrollRegion = &SaveScroll;
const char *Labels[] = {Localize("First finish"), Localize("Personal best"), Localize("All finishes")};
CUIRect Search = Line(Body, 21), A, Mode;
Search.VSplitRight(std::min(154.f, Body.w * .32f), &Search, &Mode);
Mode.VMargin(2, &Mode);
const int Option = Ui()->DoDropDown(&Mode, g_Config.m_EroFinishSave, Labels, 3, SaveMode);
if(Option >= 0 && Option < 3)
	g_Config.m_EroFinishSave = Option;
static bool ShowImport = false;
Search.VSplitRight(90, &Search, &A);
if(Action(0, A, Localize("Import KoG"), ShowImport))
	ShowImport = !ShowImport;
static CLineInputBuffered<256> Profile;
static int PreviewIndex = 0;
if(ShowImport || F::Import)
{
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
}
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
		auto Text = M->m_Category + " · " + std::to_string(M->m_Stars) + " ★ · " + Localize("Points") + " " + std::to_string(M->m_Cost) + " · " + M->m_Author;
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
static CUi::SSelectionPopupContext Menu;
static CUi::SConfirmPopupContext Delete;
static CScrollRegion MenuScroll;
static std::string ContextId;
auto Context = [&](const F::CResult &Entry) {
	ContextId = Entry.m_Id;
	Menu.Reset();
	Menu.m_pScrollRegion = &MenuScroll;
	Menu.m_Width = 172;
	Menu.m_EntryHeight = 20;
	Menu.m_EntrySpacing = 2;
	Menu.m_EntryPadding = 3;
	Menu.m_FontSize = 11;
	Menu.m_vEntries = {Localize("Copy"), Localize(Entry.m_Fav ? "Remove from favorites" : "Add to favorites"), Localize("Open folder"), Localize("Delete")};
	Ui()->ShowPopupSelection(Ui()->MouseX(), Ui()->MouseY(), &Menu);
};
if(Menu.m_SelectionIndex >= 0 || Delete.m_Result != CUi::SConfirmPopupContext::UNSET)
{
	auto It = std::find_if(F::Items.begin(), F::Items.end(), [&](const auto &R) { return R.m_Id == ContextId; });
	if(It != F::Items.end())
	{
		if(Delete.m_Result == CUi::SConfirmPopupContext::CONFIRMED)
		{
			F::Push(F::REMOVE, *It);
			Preview = false;
		}
		else if(Menu.m_SelectionIndex == 0)
			F::Push(F::COPY, *It);
		else if(Menu.m_SelectionIndex == 1)
			F::Push(F::STAR, *It);
		else if(Menu.m_SelectionIndex == 2)
		{
			char Path[IO_MAX_PATH_LENGTH];
			Storage()->GetCompletePath(IStorage::TYPE_SAVE, "finish-cards", Path, sizeof(Path));
			Client()->ViewFile(Path);
		}
		else if(Menu.m_SelectionIndex == 3)
		{
			Delete.Reset();
			Delete.YesNoButtons();
			str_copy(Delete.m_aMessage, Localize("Delete this card?"));
			Ui()->ShowPopupConfirm(Ui()->MouseX(), Ui()->MouseY(), &Delete);
		}
	}
	Menu.m_SelectionIndex = -1;
	Delete.m_Result = CUi::SConfirmPopupContext::UNSET;
}
auto Draw = [&](const F::CResult &R, const CUIRect &Box) {
	const int Rgb = R.Accent();
	const ColorRGBA Tone((Rgb >> 16) / 255.f, ((Rgb >> 8) & 255) / 255.f, (Rgb & 255) / 255.f, 1);
	const ColorRGBA White(.97f, .97f, .99f, 1), Muted(.78f, .78f, .83f, 1);
	const auto Before = TextRender()->GetTextColor();
	Box.Draw(ColorRGBA(.098f, .098f, .118f, 1), IGraphics::CORNER_ALL, 6);
	auto Label = [&](float X, float Y, float W, float H, float Size, const char *Text, ColorRGBA Color, int Align = TEXTALIGN_ML) {
		CUIRect Cell{Box.x + X * Box.w, Box.y + Y * Box.h, W * Box.w, H * Box.h};
		TextRender()->TextColor(Color);
		FitLabel(Cell, Text, std::max(9.f, Box.h * Size), Align);
	};
	Label(.034f, .045f, .68f, .17f, .105f, R.m_Name, R.m_Fav ? Tone : Muted);
	Label(.79f, .045f, .17f, .17f, .09f, "EroClient", Muted, TEXTALIGN_MR);
	EroBg::DrawLogo(Graphics(), Box.x + Box.w * .758f, Box.y + Box.h * .07f, Box.h * .11f);
	CUIRect Bar{Box.x + Box.w * .038f, Box.y + Box.h * .26f, 2, Box.h * .33f};
	Bar.Draw(Tone, IGraphics::CORNER_ALL, 1);
	Label(.06f, .215f, .91f, .239f, .196f, R.m_Map, White);
	std::string Info = R.m_Category.empty() ? Localize(R.Label()) : R.m_Category;
	if(R.m_Stars > 0)
		Info += "   " + std::to_string(R.m_Stars) + " ★";
	Label(.06f, .455f, .9f, .164f, .107f, Info.c_str(), Tone);
	CUIRect Separator{Box.x + Box.w * .04f, Box.y + Box.h * .66f, Box.w * .92f, .6f};
	Separator.Draw(White.WithAlpha(.13f), 0, 0);
	Label(.034f, .705f, .43f, .23f, .157f, R.Clock().c_str(), White);
	auto Points = R.Points();
	if(Points.starts_with("Points: "))
		Points = std::string(Localize("Points")) + ": " + std::to_string(R.m_ExportMap.m_Cost);
	Label(.47f, .705f, .204f, .23f, .10f, Points.c_str(), Tone, TEXTALIGN_MC);
	Label(.685f, .705f, .28f, .23f, .088f, R.m_Date.c_str(), Muted, TEXTALIGN_MR);
	TextRender()->TextColor(Before);
};
const F::CResult *SelectedCard = nullptr;
if(Preview)
{
	for(auto R : Results)
		if(R->m_Id == Chosen)
		{
			SelectedCard = R;
			break;
		}
	if(!SelectedCard)
		Preview = false;
}
if(!Results.empty())
{
	const float Room = std::max(40.f, Bounds.y + Bounds.h - Body.y - 25);
	if(Preview && SelectedCard)
	{
		const float Width = std::min(Body.w, std::max(1.f, Room - 24) * 3);
		auto Box = Line(Body, Width / 3);
		Box.VMargin((Box.w - Width) * .5f, &Box);
		Draw(*SelectedCard, Box);
		MapLine(*SelectedCard);
		const int Hit = Ui()->DoButtonLogic(SelectedCard, 0, &Box, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
		if(Hit == 1)
			Preview = false;
		else if(Hit == 2)
			Context(*SelectedCard);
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
		const int Columns = Area.w >= 750 ? 3 : Area.w >= 494 ? 2 : 1;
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
			if(Ui()->MouseHovered(&Box))
				Box.Draw(Highlight.WithAlpha(.65f), IGraphics::CORNER_ALL, 5);
			const int Hit = Ui()->DoButtonLogic(&Entry, 0, &Box, BUTTONFLAG_LEFT | BUTTONFLAG_RIGHT);
			if(Hit == 1)
				Clicked = &Entry;
			else if(Hit == 2)
				Context(Entry);
			Box.Margin(1, &Box);
			Draw(Entry, Box);
		}
		Grid.End();
		if(Clicked)
		{
			Chosen = Clicked->m_Id;
			Preview = true;
		}
	}
}
auto Message = Line(Body, 17);

char Footer[256];
str_format(Footer, sizeof(Footer), "%s  ·  %d", Localize(F::Status.empty() ? (Results.empty() ? "No cards" : "Victory cards") : F::Status.c_str()), int(Results.size()));
FitLabel(Message, Footer, 11, TEXTALIGN_MC);
