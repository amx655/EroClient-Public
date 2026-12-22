#include "ero_widgets.h"
#include "ero_audio.h"
#include "ero_settings_memory.h"
#include "ero_browser_style.h"
#include "ero_experience.h"
#include "ero_migration.h"

#include "ero_backgrounds.h"
#include "ero_performance.h"
#include "ero_storage.h"
#include "ero_team.h"
#include "ero_themes.h"
#include "sounds.h"

#include <base/io.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/engine.h>
#include <engine/shared/config.h>
#include <engine/sound.h>
#include <engine/storage.h>
#include <engine/textrender.h>

#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/ui_scrollregion.h>
#include <game/localization.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace EroExperience
{
	namespace
	{
		// Explicit allowlist. Settings files never carry console commands or credentials.
		enum
		{
			VISUAL,
			AUDIO,
			LAYOUT,
			INTERFACE
		};
		struct Option
		{
			int *Ptr;
			int Default, Min, Max, Group;
			const char *Title;
		};
#define FIELD(Key, Default, Min, Max, Group, Label) {&g_Config.m_##Key, Default, Min, Max, Group, Label}
		Option Fields[] = {FIELD(ClShowOthersAlpha, 40, 0, 100, VISUAL, "Other teams"), FIELD(ClNamePlates, 1, 0, 1, VISUAL, "Player names"),
			FIELD(ClNamePlatesClan, 0, 0, 1, VISUAL, "Clan names"), FIELD(ClNamePlatesIds, 0, 0, 1, VISUAL, "Player IDs"),
			FIELD(ClShowEmotes, 1, 0, 1, VISUAL, "Emotes"), FIELD(ClFreezeStars, 0, 0, 1, VISUAL, "Freeze stars"),
			FIELD(GfxHighDetail, 1, 0, 1, VISUAL, "Map details"), FIELD(ClShowQuads, 1, 0, 1, VISUAL, "Background quads"),
			FIELD(SndVolume, 30, 0, 100, AUDIO, "Master volume"), FIELD(SndGameVolume, 30, 0, 100, AUDIO, "Game effects"),
			FIELD(EroUiVolume, 30, 0, 100, AUDIO, "Ero interface"), FIELD(EroUiClicks, 0, 0, 1, AUDIO, "Button sounds"),
			FIELD(EroUiAlerts, 1, 0, 1, AUDIO, "Module alerts"), FIELD(EroUiMute, 0, 0, 1, AUDIO, "Mute interface"),
			FIELD(EroPerfX, 98, 0, 100, LAYOUT, "Performance+ X"), FIELD(EroPerfY, 14, 0, 100, LAYOUT, "Performance+ Y"),
			FIELD(EroPerfScale, 100, 70, 160, LAYOUT, "Performance+ scale"), FIELD(EroPerfOpacity, 90, 15, 100, LAYOUT, "Performance+ opacity"),
			FIELD(EroTeamX, 2, 0, 100, LAYOUT, "Team+ X"), FIELD(EroTeamY, 43, 0, 100, LAYOUT, "Team+ Y"),
			FIELD(EroTeamScale, 100, 70, 160, LAYOUT, "Team+ scale"), FIELD(EroTeamOpacity, 87, 15, 100, LAYOUT, "Team+ opacity"),
			FIELD(EroTransitions, 1, 0, 3, INTERFACE, "Motion level"), FIELD(ClShowhudScore, 1, 0, 1, INTERFACE, "Score panel"),
			FIELD(EroTeamRows, 6, 2, 12, INTERFACE, "Team rows"), FIELD(EroChat, 0, 0, 1, INTERFACE, "Ero Chat+"),
			FIELD(EroTeamHud, 0, 0, 1, INTERFACE, "Team HUD"), FIELD(EroPerfEnabled, 0, 0, 1, INTERFACE, "Performance HUD"),
			FIELD(EroPerfMetrics, 127, 0, 127, INTERFACE, "Performance metrics"), FIELD(EroPerfThreshold, 25, 1, 250, INTERFACE, "Spike threshold"),
			FIELD(EroConnectSounds, 0, 0, 1, INTERFACE, "Connect+ sounds"), FIELD(EroTeamSounds, 0, 0, 1, INTERFACE, "Team+ sounds"),
			FIELD(EroPerfSounds, 0, 0, 1, INTERFACE, "Performance+ sounds")};
#undef FIELD
		constexpr int Count = std::size(Fields);
		using Values = std::array<int, Count>;
		Values Snapshot(bool Defaults = false)
		{
			Values V{};
			for(int i = 0; i < Count; i++)
				V[i] = Defaults ? Fields[i].Default : *Fields[i].Ptr;
			return V;
		}
		bool Valid(const Values &V)
		{
			for(int i = 0; i < Count; i++)
				if(V[i] < Fields[i].Min || V[i] > Fields[i].Max)
					return false;
			return true;
		}
		void Apply(const Values &V, int Group = -1)
		{
			if(Valid(V))
				for(int i = 0; i < Count; i++)
					if(Group < 0 || Group == Fields[i].Group)
						*Fields[i].Ptr = V[i];
		}
		Values Preset(int Index)
		{
			auto V = Snapshot(true);
			constexpr int Presets[3][8] = {{30, 1, 0, 0, 0, 0, 0, 0}, {55, 1, 0, 1, 1, 0, 1, 1}, {85, 1, 1, 1, 1, 1, 1, 1}};
			if(Index >= 0 && Index < 3)
			{
				std::copy_n(Presets[Index], 8, V.begin());
				V[22] = Index;
				V[23] = Index != 0;
				V[24] = Index == 0 ? 4 : 6;
				V[16] = V[20] = Index == 0 ? 85 : 100;
				V[10] = Index == 0 ? 0 : 25;
			}
			return V;
		}
		struct Record
		{
			char Name[64]{};
			Values Data{};
		};
		constexpr int Capacity = 16;
		struct Archive
		{
			unsigned Version = 11201;
			int Size = 0;
			Record Items[Capacity]{};
		};
		Archive Profiles, Backup, Committed;
		constexpr const char *VisualPath = "ero_visual_112.bin";
		constexpr const char *ProfilesPath = "ero_profiles_112.bin", *BackupPath = "ero_backup_112.bin";
		bool Read(IStorage *S, const char *Path, Archive &Out)
		{
			auto F = S->OpenFile(Path, IOFLAG_READ, IStorage::TYPE_SAVE);
			if(!F)
				return false;
			Archive A{};
			bool Ok = io_length(F) == sizeof(A) && io_read(F, &A, sizeof(A)) == sizeof(A);
			io_close(F);
			if(!Ok || A.Version != 11201 || A.Size < 0 || A.Size > Capacity)
				return false;
			for(int i = 0; i < A.Size; i++)
			{
				auto &Item = A.Items[i];
				if(!Item.Name[0] || Item.Name[63] || !str_utf8_check(Item.Name) || str_has_cc(Item.Name) || !Valid(Item.Data))
					return false;
			}
			Out = A;
			return true;
		}
		bool Recover(IStorage *S, const char *Path, bool Single)
		{
			if(S->FileExists(Path, IStorage::TYPE_SAVE))
				return true;
			char Temp[96];
			str_format(Temp, sizeof(Temp), "%s.tmp", Path);
			if(!S->FileExists(Temp, IStorage::TYPE_SAVE))
				return false;
			Archive Test;
			if(!Read(S, Temp, Test) || (Single && Test.Size != 1))
				return false;
			return EroStorage::Replace(S, Temp, Path);
		}
		enum class Task
		{
			None,
			Save,
			Check,
			StoreBackup,
			ReadBackup,
			SaveVisual
		};
		Task Pending = Task::None;
		bool ProfilesInvalid = false, Checked = false;
		int Faults = 0, MissingSlots = 0;
		const char *Status = nullptr;
		int Page = -1, Selected = 0, VisualIndex = -1, Target = 0, ResetGroup = 0;
		Values Draft{}, Custom{};
		bool HaveCustom = false, Help = false, Intro = false, Grid = true, BackupReady = false;
		int ConfirmAction = 0;
		CLineInputBuffered<64> Name, Search;
		CScrollRegion aScroll[6];
		double Start = 0;
		bool Enter = true;
		void SelectProfile(int I)
		{
			Selected = I;
			ConfirmAction = 0;
			if(I >= 4)
				Name.Set(Profiles.Items[I - 4].Name);
			else
				Name.Set("");
		}
		struct CStorageTask final : IJob
		{
			IStorage *S;
			Task Kind;
			Archive Data;
			int Problems = 0, Missing = 0, Configured = 0, Available = 0;
			bool Ok = false;
			CStorageTask(IStorage *Storage, Task T) : S(Storage), Kind(T) {}
			void Run() override
			{
				switch(Kind)
				{
				case Task::Check:
					Scan();
					Ok = true;
					break;
				case Task::Save: Ok = EroStorage::Write(S, ProfilesPath, &Data, sizeof(Data)); break;
				case Task::SaveVisual: Ok = Valid(Data.Items[0].Data) && EroStorage::Write(S, VisualPath, &Data, sizeof(Data)); break;
				case Task::StoreBackup: Ok = Valid(Data.Items[0].Data) && EroStorage::Write(S, BackupPath, &Data, sizeof(Data)); break;
				case Task::ReadBackup: Ok = Read(S, BackupPath, Data) && Data.Size == 1; break;
				case Task::None: break;
				}
			}
			void Scan()
			{
				if(!S->FileExists("ero_scenes.png", IStorage::TYPE_ALL))
					Problems |= 2;
				for(int i = 0; i < 4; i++)
				{
					char File[64];
					str_format(File, sizeof(File), "ero_custom_%d.png", i);
					bool Exists = S->FileExists(File, IStorage::TYPE_SAVE);
					if((Exists || (Configured & (1 << i)) || (Available & (1 << i))) && (!Exists || !(Available & (1 << i))))
						Missing |= 1 << i;
				}
				for(auto Map : EroBg::Maps)
					for(auto Variant : {"day", "night"})
					{
						char File[96];
						str_format(File, sizeof(File), "themes/%s_%s.map", Map, Variant);
						if(!S->FileExists(File, IStorage::TYPE_ALL))
							Problems |= 4;
					}
				Archive Test;
				if(S->FileExists(ProfilesPath, IStorage::TYPE_SAVE) && !Read(S, ProfilesPath, Test))
					Problems |= 8;
				if(S->FileExists(BackupPath, IStorage::TYPE_SAVE) && (!Read(S, BackupPath, Test) || Test.Size != 1))
					Problems |= 16;
				if(S->FileExists(VisualPath, IStorage::TYPE_SAVE) && (!Read(S, VisualPath, Test) || Test.Size != 1))
					Problems |= 64;
			}
		};
		std::shared_ptr<CStorageTask> Active;

	}
	static int Samples[7] = {-1, -1, -1, -1, -1, -1, -1};
	static int Queued = -1, Preview = -1;
	void Feedback(EFeedback Type)
	{
		// Generic button feedback is superseded by a more specific action in the same frame.
		if(Queued < 0 || Type != CLICK)
			Queued = Type;
	}
	static void FlushAudio(CGameClient *G)
	{
		const bool Test = Preview >= 0;
		const int Id = Test ? Preview : Queued;
		Preview = Queued = -1;
		if(Id < 0 || Samples[Id] < 0 || !g_Config.m_SndEnable || !g_Config.m_SndVolume || !g_Config.m_EroUiVolume || g_Config.m_EroUiMute || Quiet)
			return;
		if(!Test && (!(g_Config.m_EroUiCategories & (1 << Id)) || !(Id >= NOTICE ? g_Config.m_EroUiAlerts : g_Config.m_EroUiClicks)))
			return;
		static int64_t Last = 0, Played[7]{};
		const auto Now = time_get();
		if(Now - Last < time_freq() / 20 || Now - Played[Id] < time_freq() / 6)
			return;
		Last = Played[Id] = Now;
		G->Sound()->SetChannel(CSounds::CHN_ERO, g_Config.m_EroUiVolume * .01f, 0.f);
		G->Sound()->Play(CSounds::CHN_ERO, Samples[Id], 0, .45f);
	}
	void AudioShutdown(CGameClient *G)
	{
		for(int &Id : Samples)
			if(Id >= 0)
			{
				G->Sound()->UnloadSample(Id);
				Id = -1;
			}
	}
	// Collections use only the visual group of the existing Profiles+ allowlist.
	CVisualValues CollectionVisuals()
	{
		CVisualValues Visuals;
		const auto V = Snapshot();
		std::copy_n(V.begin(), Visuals.size(), Visuals.begin());
		return Visuals;
	}

	bool ValidVisuals(const CVisualValues &Visuals)
	{
		auto V = Snapshot(true);
		std::copy(Visuals.begin(), Visuals.end(), V.begin());
		return Valid(V);
	}

	void ApplyVisuals(const CVisualValues &Visuals)
	{
		auto V = Snapshot(true);
		std::copy(Visuals.begin(), Visuals.end(), V.begin());
		Apply(V, VISUAL);
	}

	void Init(CGameClient *G)
	{
		if(g_Config.m_SndEnable)
			for(int i = 0; i < 7; ++i)
			{
				char File[64];
				str_format(File, sizeof(File), "audio/ero_ui_%d.opus", i);
				Samples[i] = G->Sound()->LoadOpus(File);
			}
		auto S = G->Storage();
		Recover(S, BackupPath, true);
		Recover(S, VisualPath, true);
		Recover(S, ProfilesPath, false);
		ProfilesInvalid = !Read(S, ProfilesPath, Profiles) && (S->FileExists(ProfilesPath, IStorage::TYPE_SAVE) || S->FileExists("ero_profiles_112.bin.tmp", IStorage::TYPE_SAVE));
		Committed = Profiles;
		Archive V;
		if(Read(S, VisualPath, V) && V.Size == 1)
		{
			HaveCustom = true;
			Custom = V.Items[0].Data;
		}
	}
	void Update(CGameClient *G, bool Shutdown)
	{
		if(!Shutdown && (Queued >= 0 || Preview >= 0))
			FlushAudio(G);
		if(!Active && Pending == Task::None)
			return;
		if(!Active)
		{
			Active = std::make_shared<CStorageTask>(G->Storage(), Pending);
			auto &Job = *Active;
			Pending = Task::None;
			switch(Job.Kind)
			{
			case Task::Check:
			{
				if(!Valid(Snapshot()))
					Job.Problems |= 1;
				if(g_Config.m_EroHomeScene == 5 && !EroBg::Available(5))
					Job.Problems |= 32;
				const char *Slots[] = {g_Config.m_EroImage0, g_Config.m_EroImage1, g_Config.m_EroImage2, g_Config.m_EroImage3};
				for(int i = 0; i < 4; i++)
				{
					if(*Slots[i])
						Job.Configured |= 1 << i;
					if(EroBg::Available(15 + i))
						Job.Available |= 1 << i;
				}
				break;
			}
			case Task::Save:
				if(ProfilesInvalid)
				{
					Profiles = Committed;
					SelectProfile(0);
					Active.reset();
					Status = "File unavailable or invalid";
					return;
				}
				Job.Data = Profiles;
				break;
			case Task::SaveVisual:
				Job.Data.Size = 1;
				str_copy(Job.Data.Items[0].Name, "Custom");
				Job.Data.Items[0].Data = Snapshot(true);
				std::copy_n(Custom.begin(), 8, Job.Data.Items[0].Data.begin());
				break;
			case Task::StoreBackup:
				Job.Data.Size = 1;
				str_copy(Job.Data.Items[0].Name, "EroClient");
				Job.Data.Items[0].Data = Snapshot();
				break;
			default: break;
			}
			if(!Shutdown)
			{
				G->Engine()->AddJob(Active);
				return;
			}
			Active->Run();
		}
		else if(!Active->Done())
			return;
		auto Job = std::move(Active);
		Status = nullptr;
		if(Job->Kind == Task::Check)
		{
			Faults = Job->Problems;
			MissingSlots = Job->Missing;
			Checked = true;
		}
		if(Job->Kind == Task::Save)
		{
			if(Job->Ok)
			{
				Committed = Job->Data;
				Feedback(CONFIRM);
				Status = "Saved locally";
			}
			else
			{
				Profiles = Committed;
				SelectProfile(0);
			}
		}
		if(Job->Kind == Task::StoreBackup && Job->Ok)
			Status = "Backup saved";
		if(Job->Kind == Task::ReadBackup)
		{
			BackupReady = Job->Ok;
			if(Job->Ok)
				Backup = Job->Data;
		}
		if(Job->Kind == Task::SaveVisual && Job->Ok)
			Status = "Applied";
		if(!Job->Ok)
		{
			Status = "File unavailable or invalid";
			if(!Shutdown)
				Cue(G, SOUND_CHAT_HIGHLIGHT);
		}
	}
	void Open(int Section)
	{
		Page = Section;
		Start = double(time_get()) / time_freq();
		Enter = true;
		Help = EroMemory::Flag(48 + Section - 6);
		Status = nullptr;
		BackupReady = Checked = false;
		ConfirmAction = 0;
		Draft = Snapshot();
		VisualIndex = -1;
		Intro = !g_Config.m_EroGuideSeen;
		if(Section == 9 && !g_Config.m_EroHudSeen && !Intro)
			Help = true;
	}
	void Cue(CGameClient *, int Sound, bool Alert, bool Test)
	{
		if(Test)
			Preview = CLICK;
		else
			Feedback(Sound == SOUND_CHAT_HIGHLIGHT ? WARNING : Alert ? NOTICE : Sound == SOUND_PICKUP_ARMOR ? TOGGLE : Sound == SOUND_CHAT_SERVER ? CONFIRM : Sound == SOUND_PICKUP_HEALTH ? BACK : CLICK);
	}

	namespace
	{
		const char *Titles[] = {"Visual", "Profiles", "Audio", "HUD Studio", "Stability", "Ero Guide"};
		const char *Summary[] = {"Preview map details, labels and effects before applying.", "Compare and save visual, HUD and sound settings.",
			"Adjust game and interface sounds separately.", "Drag the panels to arrange your game screen.",
			"Check local files and back up supported settings.", "Search for a setting and open its module."};
		const char *Steps[][4] = {{"Choose a style or select Custom.", "Check the sample and compare changed values.", "Apply to change the game view.",
						  "Reset previews the standard DDNet values."},
			{"Enter a name and save the current settings.", "Pick a card to see every change below.",
				"Apply, then confirm. Controls stay unchanged.", "Edit renames a copy or replaces its settings."},
			{"Adjust master and game volume first.", "Test the Ero channel with the test button.",
				"Module alerts also require each module’s own sound switch.", "Focus mode lasts until you turn it off or exit."},
			{"Select Performance+ or Team+.", "Drag the panel. Enable the grid for precise alignment.",
				"Adjust size and opacity. Align snaps to the nearest corner.", "Save your layout. Enable each HUD in its own tab."},
			{"Run the check and review each issue.", "Create a backup before resetting a module.", "Restore shows differences. Confirm to apply.",
				"Only listed settings are included. Files and passwords are excluded."},
			{"Enter a word such as volume, team or effects.", "Select a result to open the corresponding module.",
				"Hover over a question mark for help.", "More opens the instructions again."}};
		const char *Hints[] = {"Opacity of other teams. Your team stays visible.", "Show names above players for easier recognition.",
			"Add the clan below a name when names are enabled.", "Show player numbers next to names for team chat.",
			"Show your and other players’ emotes and enable the emote wheel. Default on.", "Show classic star particles on freeze events.",
			"Disable optional layers to reduce drawing on detailed maps.", "Toggle decorative background shapes, leaving collision intact.",
			"Controls every sound, including the interface.", "Adjust gameplay sounds without changing voice or chat.",
			"Controls Ero buttons and alerts independently of chat.", "Enable short feedback in the new modules.",
			"Allow sounds enabled in individual Ero modules.", "Silence Ero sounds while keeping the game audible."};
		const char *ProfileNames[] = {"KoG Competitive", "Comfort", "Visual", "DDNet / Ero"};
		const char *VisualNames[] = {"Competitive", "Balanced", "Beautiful", "Custom"};
	}
	void Draw(CGameClient *G, CUIRect R, int &Section, int Folder, bool ResetNow)
	{
		static int PreviousFolder = 0;
		if(Section != Page || PreviousFolder != Folder)
			Open(Section);
		PreviousFolder = Folder;
		const int Part = Folder % 10;
		const int M = Page - 6;
		auto &Scroll = aScroll[M];
		Target = EroMemory::Index(EroMemory::HUD_TARGET, 1);
		Grid = EroMemory::Flag(46, true);
		auto *U = G->Ui();
		auto *Text = G->TextRender();
		const auto T = EroThemes::Current();
		auto Base = EroThemes::Blend(ColorRGBA(0x202126u), T.m_Panel, .09f);
		auto Ink = EroThemes::Readable(T.m_Text, Base);
		auto Muted = EroThemes::Blend(Ink, Base, .22f);
		auto Accent = EroThemes::Readable(T.m_Accent, Base);
		auto Raised = EroThemes::Blend(Base, Ink, .055f);
		auto Old = Text->GetTextColor();
		double Now = double(time_get()) / time_freq();
		static double Last = -1;
		float Dt = float(std::clamp(Now - Last, 0., .1));
		Last = Now;
		auto Ease = [&](float &X, float Goal, float Sec) {
			float D = g_Config.m_EroTransitions == 0 || Enter ? 1.f : Dt / MotionSeconds(g_Config.m_EroTransitions, Sec);
			X += std::clamp(Goal - X, -D, D);
			return X;
		};
		auto Label = [&](CUIRect L, const char *S, float Size, ColorRGBA Color, int Align = TEXTALIGN_ML) {
			Text->TextColor(Color);
			U->DoLabel(&L, S, Size, Align);
			Text->TextColor(Old);
		};
		auto Line = [](CUIRect &A, float H, float Gap = 5.f) {
			CUIRect L;
			A.HSplitTop(H, &L, &A);
			A.HSplitTop(Gap, nullptr, &A);
			return L;
		};
		auto Cell = [](CUIRect A, int I, int N) {
			float Width = (A.w + 5) / N;
			return CUIRect{A.x + I * Width, A.y, Width - 5, A.h};
		};
		auto Card = [&](CUIRect L) {
			EroBrowserStyle::Divider(L);
			L.Margin(8, &L);
			return L;
		};
		static CButtonContainer Keys[248];
		static float Hover[248]{}, On[248]{}, Press[248]{}, Pos[128]{}, Glow[128]{};
		static int LastValue[128]{};
		const char *Tip = nullptr;
		auto Hint = [&](CUIRect L, const char *S) {
			L.VSplitRight(17, nullptr, &L);
			Label(L, "?", 12, Accent, TEXTALIGN_MC);
			if(g_Config.m_EroSmartHints && U->MouseHovered(&L))
				Tip = Localize(S);
		};
		auto Button = [&](int Id, CUIRect L, const char *S, bool Active = false, int Sound = SOUND_CHAT_CLIENT) {
			float H = Ease(Hover[Id], U->MouseHovered(&L), .10f);
			float K = Ease(On[Id], Active, .15f);
			float P = Ease(Press[Id], U->ActiveItem() == &Keys[Id], .08f);
			bool Click = U->DoButtonLogic(&Keys[Id], 0, &L, BUTTONFLAG_LEFT);
			auto Fill = EroThemes::Blend(Raised, T.m_Accent, .30f * K + .10f * H + .15f * P);
			if(S)
				L.Draw(Fill, IGraphics::CORNER_ALL, 4);
			else
				EroBrowserStyle::Divider(L);
			if(S && K > .01f)
				CUIRect{L.x + 3, L.y + 6, 2, L.h - 12}.Draw(Accent.WithAlpha(K), IGraphics::CORNER_ALL, 1);
			if(S)
			{
				L.VMargin(5, &L);
				Label(L, S, 11.5f, EroThemes::Readable(Ink, Fill), TEXTALIGN_MC);
			}
			if(Click)
			{
				if(Sound >= 0)
					Cue(G, Sound);
				Status = nullptr;
			}
			return Click;
		};
		auto Switch = [&](int Id, CUIRect L, int &Value, const char *Title, const char *Info) {
			bool Click = Button(Id, L, nullptr, Value != 0, SOUND_PICKUP_ARMOR);
			if(Click)
				Value = !Value;
			L.VMargin(7, &L);
			CUIRect Track;
			L.VSplitRight(30, &L, &Track);
			if(Info)
			{
				Hint(L, Info);
				L.VSplitRight(18, &L, nullptr);
			}
			Label(L, Title, 11.5f, Ink);
			Track.HMargin((Track.h - 14) / 2, &Track);
			Track.Draw(EroThemes::Blend(EroThemes::Blend(Base, Ink, .22f), T.m_Accent, On[Id]), IGraphics::CORNER_ALL, 7);
			CUIRect{Track.x + 2 + 16 * On[Id], Track.y + 2, 10, 10}.Draw(Ink, IGraphics::CORNER_ALL, 5);
			return Click;
		};
		auto Slider = [&](int Id, CUIRect L, int &Value, int Min, int Max, const char *Title, const char *Info) {
			L = Card(L);
			auto Head = Line(L, 15, 0);
			CUIRect Number;
			if(Info)
			{
				Hint(Head, Info);
				Head.VSplitRight(20, &Head, nullptr);
			}
			Head.VSplitRight(45, &Head, &Number);
			Label(Head, Title, 11.5f, Ink);
			auto Hit = Line(L, 17, 0);
			CUIRect Rail;
			Hit.VMargin(6, &Rail);
			if(U->MouseHovered(&Hit))
			{
				U->SetHotItem(&Keys[Id]);
				if(U->MouseButtonClicked(0))
					U->SetActiveItem(&Keys[Id]);
			}
			if(U->CheckActiveItem(&Keys[Id]))
			{
				if(!U->MouseButton(0))
					U->SetActiveItem(nullptr);
				else
					Value = Min + round_to_int((Max - Min) * std::clamp((U->MouseX() - Rail.x) / Rail.w, 0.f, 1.f));
			}
			float K = Ease(Pos[Id], float(Value - Min) / (Max - Min), .10f);
			if(Value != LastValue[Id])
			{
				LastValue[Id] = Value;
				Glow[Id] = 1;
			}
			char Buf[32];
			str_format(Buf, sizeof(Buf), "%d%%", Value);
			Label(Number, Buf, 11, EroThemes::Blend(Accent, Ink, Ease(Glow[Id], 0, .14f)), TEXTALIGN_MR);
			Rail.HMargin(6.5f, &Rail);
			Rail.Draw(Ink.WithAlpha(.17f), IGraphics::CORNER_ALL, 2);
			Rail.w *= K;
			if(Rail.w > 0)
				Rail.Draw(T.m_Accent, IGraphics::CORNER_ALL, std::min(2.f, Rail.w / 2));
			CUIRect{Rail.x + Rail.w - 5, Rail.y - 3, 10, 10}.Draw(Accent, IGraphics::CORNER_ALL, 5);
			if(Info && L.h >= 12)
				Label(L, Localize(Info), 10, Muted);
		};
		auto Diff = [&](CUIRect &A, const Values &V, int Group) {
			int N = 0;
			for(int i = 0; i < Count; i++)
				if((Group < 0 || Fields[i].Group == Group) && *Fields[i].Ptr != V[i])
				{
					auto L = Line(A, 21, 2);
					L.Draw(N++ % 2 ? Base : Raised, IGraphics::CORNER_ALL, 4);
					L.VMargin(7, &L);
					CUIRect Numbers;
					L.VSplitRight(83, &L, &Numbers);
					char B[48];
					str_format(B, sizeof(B), "%d  →  %d", *Fields[i].Ptr, V[i]);
					Label(L, Localize(Fields[i].Title), 10.5f, Ink);
					Label(Numbers, B, 11, Accent, TEXTALIGN_MR);
				}
			if(!N)
				Label(Line(A, 20), Localize("Already applied"), 11, Muted);
		};
		const auto Bounds = R;
		const auto ScrollStyle = EroBrowserStyle::ScrollStyle();
		if(Help)
			EroMemory::CScope::Select(88 + M);
		Scroll.Begin(&R, &ScrollStyle);
		R.w = std::min(R.w, 850.f);
		CUIRect Body = R;
		Body.h = 8000;
		auto Banner = Line(Body, 23, 4);
		CUIRect More;
		Banner.VSplitRight(106, &Banner, &More);
		Banner.VSplitRight(6, &Banner, nullptr);
		Hint(More, Summary[M]);
		if(Button(0, More,
			   Help   ? Localize("Back") :
			   M == 3 ? Localize("How to use") :
				    Localize("Learn more"),
			   Help, Help ? SOUND_PICKUP_HEALTH : SOUND_CHAT_CLIENT))
		{
			Help = !Help;
			Intro = false;
			g_Config.m_EroGuideSeen = 1;
			if(M == 3)
				g_Config.m_EroHudSeen = 1;
		}
		if(Status)
		{
			auto Message = Line(Body, 18);
			Label(Message, Localize(Status), 11, Accent);
		}
		if(Active || Pending != Task::None)
			Label(Line(Body, 24), Localize("Working locally…"), 11, Muted);
		else if(Intro)
		{
			auto A = Card(Line(Body, 138));
			Label(Line(A, 21), Localize("Welcome to EroClient 11.2"), 15, Ink);
			Label(Line(A, 20), Localize("Explore five tools for your KoG setup. Help is always available in Ero Guide."), 11, Muted);
			Switch(62, Line(A, 25), g_Config.m_EroUiClicks, Localize("Soft interface sounds"), "Optional clicks at 30% UI volume by default. Change categories in Audio+.");
			auto B = Line(A, 28);
			if(Button(1, Cell(B, 0, 2), Localize("Open guide"), true))
			{
				g_Config.m_EroGuideSeen = 1;
				Intro = false;
				Section = 11;
				Page = -1;
			}
			if(Button(2, Cell(B, 1, 2), Localize("Skip")))
			{
				g_Config.m_EroGuideSeen = 1;
				Intro = false;
				Help = M == 3 && !g_Config.m_EroHudSeen;
			}
		}
		else if(Help)
		{
			auto A = Card(Line(Body, 236));
			static const char *const Notes[] = {
				"Map details are on by default. Try disabling them on complex maps.",
				"No saved profiles initially. Compare before applying.",
				"UI volume starts at 30%. Button sounds are off.",
				"Both HUD scales start at 100%. Keep panels clear of the center.",
				"Checks run on request. Back up before resetting.",
				"Search starts empty. Try a setting name in either language."};
			Label(Line(A, 24), M == 3 ? Localize("Welcome to Ero HUD Studio!") : Titles[M], 15, Accent);
			for(int i = 0; i < 4; i++)
			{
				char B[384];
				str_format(B, sizeof(B), "%d.  %s", i + 1, Localize(Steps[M][i]));
				Label(Line(A, 21), B, 11.5f, Ink);
			}
			Label(Line(A, 18), Localize(Notes[M]), 11, Muted);
			Label(Line(A, 18), Localize("Performance impact depends on setup and has not been measured separately."), 10.5f, Muted);
			if(Button(3, Cell(Line(A, 28), 0, 3), Localize("Got it"), true))
			{
				Help = false;
				if(M == 3)
					g_Config.m_EroHudSeen = 1;
			}
		}
		else if(M == 0)
		{
			if(Part == 4)
			{
				using namespace EroMemory;
				{
					auto Mode = Line(Body, 23);
					if(Button(91, Cell(Mode, 0, 2), Localize("Classic"), !EroTab()))
						EroMemory::Values[TAB_CLASSIC] = 1;
					if(Button(92, Cell(Mode, 1, 2), "Ero", EroTab()))
						EroMemory::Values[TAB_CLASSIC] = 0;
					if(EroTab())
					{
						int Opacity = TabOpacity(), Scale = TabScale();
						const bool Narrow = Body.w < 380;
						auto Sizes = Line(Body, 49, 1);
						Slider(93, Narrow ? Sizes : Cell(Sizes, 0, 2), Opacity, 0, 100, Localize("Background opacity"), nullptr);
						Slider(94, Narrow ? Line(Body, 49, 1) : Cell(Sizes, 1, 2), Scale, 70, 135, Localize("Scoreboard scale"), nullptr);
						EroMemory::Values[TAB_ALPHA] = Opacity == 55 ? 0 : Opacity + 1;
						EroMemory::Values[TAB_SCALE] = Scale == 100 ? 0 : Scale;
						int Clans = !EroMemory::Values[TAB_NO_CLANS], Flags = !EroMemory::Values[TAB_NO_FLAGS];
						if(Switch(95, Line(Body, 22, 1), Clans, Localize("Show clans"), nullptr))
							EroMemory::Values[TAB_NO_CLANS] = !Clans;
						if(Switch(96, Line(Body, 22, 1), Flags, Localize("Show flags"), nullptr))
							EroMemory::Values[TAB_NO_FLAGS] = !Flags;
					}
				}
			}
			else
			{
			if(VisualIndex == -1)
			{
				VisualIndex = 3;
				for(int i = 0; i < 3; i++)
				{
					auto D = Preset(i);
					if(std::equal(D.begin(), D.begin() + 8, Draft.begin()))
						VisualIndex = i;
				}
				if(VisualIndex == 3 && HaveCustom && !std::equal(Custom.begin(), Custom.begin() + 8, Draft.begin()))
					VisualIndex = -1;
			}
			auto Cards = Line(Body, 46);
			for(int i = 0; i < 4; i++)
			{
				auto B = Cell(Cards, i, 4);
				auto V = i == 3 ? (HaveCustom ? Custom : Snapshot()) : Preset(i);
				if(Button(4 + i, B, nullptr, VisualIndex == i))
				{
					if(!HaveCustom)
					{
						Custom = Snapshot();
						HaveCustom = true;
					}
					Draft = V;
					VisualIndex = i;
				}
				B.Margin(6, &B);
				Label(Line(B, 16), Localize(VisualNames[i]), 11, Ink, TEXTALIGN_MC);
				for(int j = 0; j < 8; j++)
				{
					auto Bar = Cell(B, j, 8);
					Bar.HMargin(5, &Bar);
					Bar.Draw(Accent.WithAlpha(j == 0 ? V[0] * .01f : V[j] ? .94f :
												.15f),
						IGraphics::CORNER_ALL, 2);
				}
			}
			CUIRect Left, Right;
			auto A = Line(Body, 245);
			if(A.w < 410)
			{
				Left = A;
				Right = Body;
			}
			else
				A.VSplitMid(&Left, &Right, 9);
			const int First = Part == 1 ? 0 : Part == 2 ? 6 : 4;
			const int LastField = Part == 1 ? 4 : Part == 2 ? 8 : 6;
			if(First == 0)
				Slider(10, Line(Left, 49), Draft[0], 0, 100, Localize(Fields[0].Title), Hints[0]);
			for(int i = std::max(First, 1); i < LastField; i++)
				Switch(10 + i, Line(Left, 24, 3), Draft[i], Localize(Fields[i].Title), Hints[i]);
			if(VisualIndex >= 0 && VisualIndex < 3)
			{
				auto P = Preset(VisualIndex);
				if(!std::equal(P.begin(), P.begin() + 8, Draft.begin()))
					VisualIndex = 3;
			}
			else if(VisualIndex == -1)
			{
				auto P = Snapshot();
				if(!std::equal(P.begin(), P.begin() + 8, Draft.begin()))
					VisualIndex = 3;
			}
			if(VisualIndex == -2)
			{
				auto P = Snapshot(true);
				if(!std::equal(P.begin(), P.begin() + 8, Draft.begin()))
					VisualIndex = 3;
			}
			if(VisualIndex == 3)
			{
				Custom = Draft;
				HaveCustom = true;
			}
			auto Scene = Card(Line(Right, 126));
			float X = Scene.x + Scene.w * .5f, Y = Scene.y + 70;
			if(Draft[7])
				Scene.Draw4(Raised, Base, T.m_Accent.WithAlpha(.24f), Raised, IGraphics::CORNER_ALL, 6);
			if(Draft[6])
				for(int j = 0; j < 7; j++)
					CUIRect{Scene.x + Scene.w * (.08f + .13f * j), Y + 18 - (j % 3) * 7.f, Scene.w * .08f, 20 + (j % 3) * 7.f}.Draw(
						Accent.WithAlpha(.13f), IGraphics::CORNER_ALL, 3);
			CUIRect{Scene.x, Y + 20, Scene.w, 3}.Draw(Accent, IGraphics::CORNER_ALL, 1);
			CTeeRenderInfo Info;
			Info.Apply(G->m_Skins.CachedPreview(g_Config.m_ClDummy ? g_Config.m_ClDummySkin : g_Config.m_ClPlayerSkin));
			Info.m_Size = 40;
			G->RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, EMOTE_NORMAL, vec2(1, 0), vec2(X - 24, Y));
			G->RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, EMOTE_NORMAL, vec2(-1, 0), vec2(X + 32, Y), Draft[0] * .01f);
			if(Draft[1])
			{
				Label({X - 68, Y - 45, 88, 16}, Draft[3] ? "07  Lotus" : "Lotus", 11, Ink, TEXTALIGN_MC);
				if(Draft[2])
					Label({X - 68, Y - 57, 88, 12}, "KoG", 9, Accent, TEXTALIGN_MC);
			}
			if(Draft[4])
				Label({X + 19, Y - 45, 26, 17}, ":)", 13, Accent, TEXTALIGN_MC);
			if(Draft[5])
				Label({X - 48, Y - 31, 48, 13}, "*  *  *", 12, Accent, TEXTALIGN_MC);
			Label(Line(Right, 19), Localize("What changes?"), 12, Ink);
			Diff(Right, Draft, VISUAL);
			if(Right.y > Body.y)
				Body.HSplitTop(Right.y - Body.y, nullptr, &Body);
			auto Footer = Line(Body, 29);
			if(Button(20, Cell(Footer, 0, 3), Localize("DDNet defaults")))
			{
				const auto Defaults = Snapshot(true);
				std::copy(Defaults.begin() + First, Defaults.begin() + LastField, Draft.begin() + First);
				VisualIndex = -2;
			}
			if(Button(21, Cell(Footer, 1, 3), Localize("Cancel"), false, SOUND_PICKUP_HEALTH))
			{
				Draft = Snapshot();
				VisualIndex = -1;
			}
			if(Button(22, Cell(Footer, 2, 3), Localize("Apply"), true, SOUND_CHAT_SERVER))
			{
				Apply(Draft, VISUAL);
				if(VisualIndex == 3)
					Pending = Task::SaveVisual;
				Status = "Applied";
			}
			}
		}
		else if(M == 1)
		{
			if(Part == 2)
				EroMigration::Draw(G, Line(Body, 260), false);
			else
			{
			const auto Live = Snapshot();
			auto Get = [](int I) {
				return I < 4 ? Preset(I) : Profiles.Items[I - 4].Data;
			};
			auto Title = [](int I) {
				return I < 4 ? Localize(ProfileNames[I]) : Profiles.Items[I - 4].Name;
			};
			if(ProfilesInvalid)
				Label(Line(Body, 21), Localize("Profiles file damaged. Saving is disabled."), 11, Accent);
			const char *Details[] = {"Less detail · compact HUD", "Names and IDs · softer UI", "Map detail · emotes", "Original values"};
			auto SetName = [&](Record &Item, const char *TitleText) {
				str_copy(Item.Name, TitleText);
			};
			auto Make = [&](bool Copy) {
				if(ProfilesInvalid || Profiles.Size >= Capacity)
				{
					Status = "Cannot save more profiles";
					return;
				}
				Record Item{};
				if(Copy)
				{
					str_format(Item.Name, sizeof(Item.Name), "#%d %s", Profiles.Size + 1, Title(Selected));
					Item.Data = Get(Selected);
				}
				else
				{
					const char *S = str_utf8_skip_whitespaces(Name.GetString());
					if(!*S || str_has_cc(S))
					{
						Status = "Enter a profile name";
						return;
					}
					SetName(Item, S);
					Item.Data = Live;
				}
				if(!Valid(Item.Data))
				{
					Status = "Check settings in Stability+";
					return;
				}
				for(int j = 0; j < 4 + Profiles.Size; j++)
					if(!str_comp_nocase(Title(j), Item.Name))
					{
						Status = "Name already in use";
						return;
					}
				Profiles.Items[Profiles.Size++] = Item;
				SelectProfile(Profiles.Size + 3);
				Pending = Task::Save;
			};
			CUIRect L = Line(Body, 29), Save;
			L.VSplitRight(std::min(161.f, L.w * .4f), &L, &Save);
			L.VSplitRight(5, &L, nullptr);
			Name.SetEmptyText(Localize("Profile name"));
			U->DoEditBox(&Name, &L, 12, IGraphics::CORNER_ALL, {}, &Raised);
			if(Button(4, Save, Localize("Save current"), true, SOUND_CHAT_SERVER))
				Make(false);
			int Active = Get(Selected) == Live ? Selected : -1;
			for(int k = 0; k < 4 + Profiles.Size && Active < 0; k++)
				if(Get(k) == Live)
					Active = k;
			int Cols = Body.w > 750 ? 4 : Body.w > 520 ? 3 : Body.w > 310 ? 2 : 1;
			CUIRect Row;
			for(int i = 0; i < 4 + Profiles.Size; i++)
			{
				if(!(i % Cols))
					Row = Line(Body, 54);
				auto A = Cell(Row, i % Cols, Cols);
				auto V = Get(i);
				if(Button(10 + i, A, nullptr, Selected == i))
					SelectProfile(i);
				A.Margin(7, &A);
				auto Head = Line(A, 17);
				if(i == Active)
				{
					CUIRect Mark;
					Head.VSplitRight(10, &Head, &Mark);
					Mark.HMargin(3.5f, &Mark);
					Mark.Draw(Accent, IGraphics::CORNER_ALL, 5);
				}
				SLabelProperties Props;
				Props.m_EllipsisAtEnd = true;
				Props.m_MaxWidth = Head.w;
				Text->TextColor(Ink);
				U->DoLabel(&Head, Title(i), 12, TEXTALIGN_ML, Props);
				Text->TextColor(Old);
				char B[96];
				str_format(B, sizeof(B), "HUD %d%%  ·  %s %d%%", V[16], Localize("Sound"), V[8]);
				Label(A, i == Active ? Localize("In use") : i < 4 ? Localize(Details[i]) :
										    B,
					10, Muted);
			}
			L = Line(Body, 28);
			int N = Selected >= 4 ? 4 : 2;
			if(Button(31, Cell(L, 0, N), Localize("Apply"), true))
				ConfirmAction = 1;
			if(Button(32, Cell(L, 1, N), Localize("Duplicate")))
				Make(true);
			if(N == 4)
			{
				if(Button(33, Cell(L, 2, 4), Localize("Edit")))
					ConfirmAction = 2;
				if(Button(34, Cell(L, 3, 4), Localize("Delete")))
					ConfirmAction = 3;
			}
			if(ConfirmAction == 2)
			{
				Label(Line(Body, 18), Localize("Edit the name above or replace the saved settings."), 11, Ink);
				L = Line(Body, 26);
				if(Button(35, Cell(L, 0, 3), Localize("Rename")))
				{
					auto S = str_utf8_skip_whitespaces(Name.GetString());
					bool Ok = *S != 0 && !str_has_cc(S);
					for(int j = 0; j < 4 + Profiles.Size; j++)
						if(j != Selected && !str_comp_nocase(S, Title(j)))
							Ok = false;
					if(Ok)
					{
						SetName(Profiles.Items[Selected - 4], S);
						ConfirmAction = 0;
						Pending = Task::Save;
					}
					else
						Status = "Choose a unique name";
				}
				if(Button(36, Cell(L, 1, 3), Localize("Overwrite")))
					ConfirmAction = 4;
				if(Button(37, Cell(L, 2, 3), Localize("Cancel")))
					ConfirmAction = 0;
			}
			else if(ConfirmAction)
			{
				Label(Line(Body, 21),
					ConfirmAction == 3 ? Localize("Delete selected profile?") :
					ConfirmAction == 4 ? Localize("Replace this profile with current settings?") :
							     Localize("Apply the listed changes?"),
					12, Accent);
				L = Line(Body, 27);
				if(Button(38, Cell(L, 0, 2), Localize("Confirm"), true, SOUND_CHAT_SERVER))
				{
					if(ConfirmAction == 1)
					{
						Apply(Get(Selected));
						Status = "Applied";
					}
					else if(ConfirmAction == 3)
					{
						for(int i = Selected - 4; i + 1 < Profiles.Size; i++)
							Profiles.Items[i] = Profiles.Items[i + 1];
						Profiles.Items[--Profiles.Size] = {};
						SelectProfile(0);
						Pending = Task::Save;
					}
					else if(ConfirmAction == 4 && Valid(Live))
					{
						Profiles.Items[Selected - 4].Data = Live;
						Pending = Task::Save;
					}
					ConfirmAction = 0;
				}
				if(Button(39, Cell(L, 1, 2), Localize("Cancel")))
					ConfirmAction = 0;
			}
			Label(Line(Body, 22), Localize("What changes?"), 13, Ink);
			Diff(Body, Get(Selected), -1);
			}
		}
		else if(M == 2)
		{
			static const char *const s_apEvents[] = {
				"Pistol", "Shotgun", "Grenade launcher", "Hammer swing", "Hammer impact", "Ninja attack",
				"Grenade explosion", "Ninja impact", "Laser shot", "Laser bounce", "Weapon switch",
				"Short pain", "Long pain", "Landing", "Double jump", "Jump", "Death", "Player spawn",
				"Skid", "Tee cry", "Hook loop", "Hook on ground", "Hook on player", "Missed hook",
				"Health pickup", "Armor pickup", "Grenade pickup", "Shotgun pickup", "Ninja pickup",
				"Weapon spawn / tele-gun", "No ammo", "Hit", "", "", "", "Flag drop", "Flag return",
				"Friendly flag grab", "Enemy flag grab", "Flag capture"};
			static_assert(std::size(s_apEvents) == EroAudio::Count);
			static CButtonContainer s_Groups[5];
			static bool s_aExpanded[] = {false, false, false, false, false};
			static int s_Event = 0, s_Slot = 1;
			static CLineInputBuffered<48> s_Name;
			static CLineInputBuffered<40> s_File;
			static bool s_Delete = false;
			static bool s_First = true;
			if(s_First)
			{
				s_Name.Set(EroAudio::Mixes[s_Slot].m_aName);
				s_First = false;
			}
			auto &Mix = EroAudio::Mixes[0];
			if(Part == 3)
			{
			if(Switch(120, Line(Body, 24), g_Config.m_SndMusic, Localize("Sakura Lo-Fi"), "Local menu music. Fades when connecting."))
				G->m_Menus.UpdateMusicState();
			Slider(121, Line(Body, 49), g_Config.m_SndBackgroundMusicVolume, 0, 100, Localize("Background music volume"), nullptr);
			}
			if(Part == 2)
			{
				EroAudio::KeepPreview();
				auto Changed = [&]() {
					EroAudio::StopPreview(G);
					EroAudio::Dirty = true;
					EroAudio::Failed = -1;
					s_Delete = false;
				};
				int Uniform = Mix.m_aSources[0].m_Pack;
				for(int i = 1; i < EroAudio::Count; ++i)
					if(EroAudio::Supported(i) && Mix.m_aSources[i].m_Pack != Uniform)
						Uniform = -1;
				const int Columns = Body.w < 440 ? 3 : 6;
				CUIRect L;
				for(int i = 0; i < 6; ++i)
				{
					if(i % Columns == 0)
						L = Line(Body, 23);
					if(Button(64 + i, Cell(L, i % Columns, Columns), EroAudio::Packs[i], Uniform == i, -1))
					{
						Mix.Select(i);
						Changed();
					}
				}
				L = Line(Body, 23);
				const bool Playing = EroAudio::PlayingSequence();
				if(Button(70, L, Playing ? Localize("Stop") : Localize("Preview pack"), Playing, -1))
				{
					if(Playing)
						EroAudio::StopPreview(G);
					else
						EroAudio::Preview(G, 0, true);
				}
				if(ResetNow)
				{
					Mix.Select(0);
					Changed();
				}
				if(!EroAudio::Ready || !g_Config.m_SndVolume || !g_Config.m_SndGameVolume)
					Label(Line(Body, 18), Localize("Check game volume and sound output."), 11, Muted);
				else if(EroAudio::Busy || EroAudio::Dirty)
					Label(Line(Body, 18), Localize("Loading sound files"), 11, Muted);
				else if(EroAudio::Failed >= 0)
				{
					char aError[192];
					str_format(aError, sizeof(aError), Localize("Classic fallback · %s"), Localize(s_apEvents[EroAudio::Failed]));
					Label(Line(Body, 18), aError, 11, Accent);
				}
				const char *apGroups[] = {"Weapons", "Movement and player", "Hook", "Pickups and flags", "My sound packs"};
				const int aStart[] = {0, 11, 20, 24, EroAudio::Count};
				for(int Group = 0; Group < 5; ++Group)
				{
					L = Line(Body, 22, 2);
					Hint(L, Group == 4 ? "Save a mix in an empty slot. Imported files must stay in ero-audio." :
						"Select an event to import. Click its pack to cycle. Listen again for the next variation.");
					L.VSplitRight(20, &L, nullptr);
					if(EroBrowserStyle::Disclosure(U, &s_Groups[Group], L, Localize(apGroups[Group]), s_aExpanded[Group]))
						s_aExpanded[Group] = !s_aExpanded[Group];
					if(!s_aExpanded[Group])
						continue;
					if(Group == 4)
					{
						L = Line(Body, 22);
						for(int j = 1; j <= 8; ++j)
						{
							char aSlot[8];
							str_format(aSlot, sizeof(aSlot), "%d%s", j, EroAudio::Mixes[j].m_aName[0] ? " •" : "");
							if(Button(72 + j, Cell(L, j - 1, 8), aSlot, s_Slot == j))
							{
								s_Slot = j;
								s_Name.Set(EroAudio::Mixes[j].m_aName);
								s_Delete = false;
							}
						}
						auto &SelectedMix = EroAudio::Mixes[s_Slot];
						const bool Exists = SelectedMix.m_aName[0];
						s_Name.SetEmptyText(Localize("Pack name"));
						L = Line(Body, 22);
						U->DoEditBox(&s_Name, &L, 12, IGraphics::CORNER_ALL, {}, &Raised);
						L = Line(Body, 23);
						const char *pName = str_utf8_skip_whitespaces(s_Name.GetString());
						if(Button(81, Cell(L, 0, Exists ? 3 : 1), Exists ? Localize("Rename") : Localize("Save")) && pName[0])
						{
							if(!Exists)
								SelectedMix = Mix;
							str_copy(SelectedMix.m_aName, pName);
							str_sanitize_cc(SelectedMix.m_aName);
							s_Delete = false;
						}
						if(Exists && Button(82, Cell(L, 1, 3), Localize("Apply")))
						{
							Mix.m_aSources = SelectedMix.m_aSources;
							Changed();
						}
						if(Exists && Button(83, Cell(L, 2, 3), s_Delete ? Localize("Confirm") : Localize("Delete"), s_Delete))
						{
							if(s_Delete)
							{
								SelectedMix = {};
								s_Name.Set("");
							}
							s_Delete = !s_Delete;
						}
						continue;
					}
					for(int i = aStart[Group]; i < aStart[Group + 1]; ++i)
					{
						if(!EroAudio::Supported(i))
							continue;
						L = Line(Body, 21, 3);
						auto &Source = Mix.m_aSources[i];
						CUIRect Pack, Play;
						L.VSplitRight(std::min(68.f, L.w * .23f), &L, &Play);
						L.VSplitRight(4, &L, nullptr);
						L.VSplitRight(std::min(118.f, L.w * .42f), &L, &Pack);
						L.VSplitRight(4, &L, nullptr);
						if(Button(128 + i, L, Localize(s_apEvents[i]), s_Event == i, -1))
							s_Event = i;
						if(Button(168 + i, Pack, Source.m_Pack == EroAudio::Imported ? Source.m_aFile : EroAudio::Packs[Source.m_Pack], false, -1))
						{
							s_Event = i;
							Source = EroAudio::CSource{Source.m_Pack >= 5 ? 0 : Source.m_Pack + 1};
							Changed();
						}
						if(Button(208 + i, Play, Localize("Listen"), false, -1))
							EroAudio::Preview(G, i, false);
						if(i != s_Event)
							continue;
						L = Line(Body, 22);
						CUIRect Import, FolderButton;
						L.VSplitRight(L.w * .26f, &L, &Import);
						L.VSplitLeft(L.w * .32f, &FolderButton, &L);
						L.VMargin(4, &L);
						s_File.SetEmptyText("sound.opus");
						U->DoEditBox(&s_File, &L, 11, IGraphics::CORNER_ALL, {}, &Raised);
						if(Button(84, FolderButton, Localize("Folder")))
							EroAudio::OpenFolder(G);
						if(Button(85, Import, Localize("Import")))
						{
							if(EroAudio::ValidFile(s_File.GetString()))
							{
								Source = EroAudio::CSource{EroAudio::Imported};
								str_copy(Source.m_aFile, s_File.GetString());
								Changed();
							}
							else
								Status = "Use A-Z, 0-9, _ or - and the .opus extension.";
						}
						Label(Line(Body, 16), Localize("ero-audio · mono Opus · 10–1000 ms · 64 KiB"), 10, Muted);
					}
				}
			}
			if(Part == 1)
			{
				for(int i = 8; i <= 9; ++i)
						Slider(i, Line(Body, 62), *Fields[i].Ptr, 0, 100, Localize(Fields[i].Title), Hints[i]);
			}
			if(Part == 4)
			{
			bool Off = !g_Config.m_SndEnable || !g_Config.m_SndVolume || !g_Config.m_EroUiVolume || g_Config.m_EroUiMute || Quiet;
			auto Row = Line(Body, 26);
			CUIRect Test;
			Row.VSplitRight(std::min(143.f, Row.w * .42f), &Row, &Test);
			Label(Row, Off ? Localize("Ero sounds muted") : Localize("Ero sounds enabled"), 12, Accent);
			if(Button(4, Test, Localize("Test sound"), false, -1))
			{
				if(Off)
					Status = "Check the volume and mute switches";
				else
					Cue(G, SOUND_CHAT_CLIENT, false, true);
			}
				Slider(10, Line(Body, 62), *Fields[10].Ptr, 0, 100, Localize(Fields[10].Title), Hints[10]);
			for(int i = 11; i <= 13; i++)
				Switch(i, Line(Body, 25, 3), *Fields[i].Ptr, Localize(Fields[i].Title), Hints[i]);
			Switch(14, Line(Body, 25, 3), g_Config.m_EroPerfSounds, Localize("Performance+ sounds"), "Play feedback when adjusting Performance+ controls.");
			int Focus = Quiet;
			if(Switch(15, Line(Body, 25, 3), Focus, Localize("Focus mode"), "Temporarily silence Ero sounds until you exit."))
				Quiet = Focus;
			static CButtonContainer FeedbackId;
			auto FeedbackRow = Line(Body, 22);
			bool Categories = EroMemory::Flag(45);
			if(EroBrowserStyle::Disclosure(U, &FeedbackId, FeedbackRow, Localize("Feedback categories"), Categories))
				EroMemory::Set(45, Categories = !Categories);
			if(Categories)
			{
				Label(Line(Body, 18), Localize("Enable button sounds for controls. Preview bypasses category switches."), 11, Muted);
				const char *Names[] = {"Click", "Toggle", "Tab", "Confirm", "Back", "Notification", "Warning"};
				for(int i = 0; i < 7; ++i)
				{
					auto L = Line(Body, 25, 4);
					CUIRect Play;
					L.VSplitRight(83, &L, &Play);
					L.VSplitRight(4, &L, nullptr);
					int Enabled = (g_Config.m_EroUiCategories >> i) & 1;
					if(Switch(40 + i, L, Enabled, Localize(Names[i]), "Enabled by default. Turn off unwanted cues. Samples are preloaded."))
						g_Config.m_EroUiCategories ^= 1 << i;
					if(Button(50 + i, Play, Localize("Test sound"), false, -1))
						Preview = i;
				}
			}
			}
		}
		else if(M == 3)
		{
			if(Part == 5)
			{
				Switch(70, Line(Body, 26), g_Config.m_EroMentionFlash, Localize("Mention banner"), nullptr);
				Switch(71, Line(Body, 26), g_Config.m_EroMentionMark, Localize("Show ! above my Tee"), nullptr);
				Switch(72, Line(Body, 26), g_Config.m_ClShowNotifications, Localize("System notifications"), nullptr);
				Switch(73, Line(Body, 26), g_Config.m_EroDesktopAlerts, Localize("Windows alerts when minimized"), nullptr);
				Switch(74, Line(Body, 26), g_Config.m_EroTimeoutAlert, Localize("Notify on confirmed timeout"), nullptr);
				Label(Line(Body, 22), Localize("Desktop alerts require system notifications. Chat text stays private."), 11, Muted);
			}
			else if(Part == 4)
			{
				int &Selected = EroWidgets::Selected;
				for(int i = 0; i < 6; ++i)
				{
					if(i % 3 == 0)
						Banner = Line(Body, 26);
					if(Button(80+i, Cell(Banner, i%3, 3), Localize(EroWidgets::Items[i].Name), Selected == i))
						Selected = i;
				}
				auto &W = EroWidgets::Items[Selected];
				Switch(86, Line(Body, 25), W.Enabled, Localize("Show selected widget"), nullptr);
				const float Ratio = G->Graphics()->ScreenAspect();
				const float H = std::min(210.f, Body.w / Ratio);
				auto Canvas = Line(Body, H);
				Canvas.VMargin((Canvas.w - H * Ratio) * .5f, &Canvas);
				Canvas.Draw(Base, IGraphics::CORNER_ALL, 5);
				for(int i = 0; i < 6; ++i)
					if(i != Selected && EroWidgets::Items[i].Enabled)
						EroWidgets::Draw(Text, Canvas, i, EroWidgets::Items[i].Example);
				const auto Box = EroWidgets::Draw(Text, Canvas, Selected, W.Example);
				Box.DrawOutline(Accent);
				static vec2 Grab;
				auto *pId = &Keys[90 + Selected];
				if(U->MouseHovered(&Box))
				{
					U->SetHotItem(pId);
					if(U->MouseButtonClicked(0))
					{
						Grab = {U->MouseX()-Box.x, U->MouseY()-Box.y};
						U->SetActiveItem(pId);
					}
				}
				if(U->CheckActiveItem(pId))
				{
					if(!U->MouseButton(0))
						U->SetActiveItem(nullptr);
					else
					{
						W.X = std::clamp(round_to_int(100*(U->MouseX()-Canvas.x-Grab.x)/std::max(1.f,Canvas.w-Box.w)),0,100);
						W.Y = std::clamp(round_to_int(100*(U->MouseY()-Canvas.y-Grab.y)/std::max(1.f,Canvas.h-Box.h)),0,100);
					}
				}
				auto Row = Line(Body, 49);
				Slider(96, Cell(Row,0,2), W.Scale,50,200,Localize("Scale"),nullptr);
				Slider(97, Cell(Row,1,2), W.Opacity,10,100,Localize("Opacity"),nullptr);
				const char *apColors[] = {"Theme", "Accent", "White", "Mint", "Gold", "Blue"};
				const char *apStyles[] = {"Minimal", "Rounded", "Accent line"};
				Row = Line(Body, 26);
				if(Button(98, Cell(Row,0,3), Localize(apColors[W.Color])))
					W.Color = (W.Color + 1) % 6;
				if(Button(99, Cell(Row,1,3), Localize(apStyles[W.Style])))
					W.Style = (W.Style + 1) % 3;
				if(Button(100, Cell(Row,2,3), Localize("Reset")) || ResetNow)
				{
					W.X=W.DefaultX; W.Y=W.DefaultY; W.Scale=W.Opacity=100;
					W.Color=W.Enabled=0; W.Style=1;
				}
				Label(Line(Body, 22), Localize("Drag the selected preview. Changes are saved automatically."), 11, Muted);
				Label(Line(Body, 22), Localize("Finish estimate uses your best time and a recent checkpoint delta."), 11, Muted);
			}
			else if(Part == 1)
			{
				Switch(101, Line(Body, 25), g_Config.m_EroMenuLogo, Localize("Main menu logo"), nullptr);
				if(Switch(102, Line(Body, 25), g_Config.m_SndMusic, Localize("Menu music player"), nullptr))
					G->m_Menus.UpdateMusicState();
				Switch(103, Line(Body, 25), g_Config.m_EroTabClock, Localize("Local time on scoreboard"), nullptr);
				Switch(4, Line(Body, 25), g_Config.m_EroPerfEnabled, "Performance HUD", nullptr);
				Switch(5, Line(Body, 25), g_Config.m_EroTeamHud, "Team HUD", nullptr);
			}
			else
			{
			auto Row = Line(Body, 26);
			if(Button(4, Row, Target ? "Team HUD" : "Performance HUD"))
				Target ^= 1;
			const int Columns = 2;
			if(Part == 2)
			{
			Row = Line(Body, 26);
			int Snap = Grid;
			if(Switch(6, Cell(Row, Columns - 2, Columns), Snap, Localize("Grid"), "Snap positions to 5% steps. Turn off for free movement."))
				Grid = Snap;
			if(Button(7, Cell(Row, Columns - 1, Columns), Localize("Align")))
			{
				int *P = &Draft[14 + Target * 4];
				P[0] = P[0] >= 50 ? 100 : 0;
				P[1] = P[1] >= 50 ? 100 : 0;
			}
			}
			float Ratio = G->Graphics()->ScreenAspect();
			float Height = std::min(204.f, Body.w / Ratio);
			auto Work = Line(Body, Height);
			Work.VMargin((Work.w - Height * Ratio) / 2, &Work);
			Work.Draw4(Base, Raised, Raised, T.m_Back, IGraphics::CORNER_ALL, 6);
			auto VLine = [&](float X, float Alpha) {
				CUIRect{X, Work.y, 1, Work.h}.Draw(Accent.WithAlpha(Alpha), 0, 0);
			};
			auto HLine = [&](float Y, float Alpha) {
				CUIRect{Work.x, Y, Work.w, 1}.Draw(Accent.WithAlpha(Alpha), 0, 0);
			};
			if(Grid)
				for(int i = 1; i < 20; i++)
				{
					VLine(Work.x + i * Work.w / 20.f, i % 5 ? .06f : .13f);
					HLine(Work.y + i * Work.h / 20.f, i % 5 ? .06f : .13f);
				}
			CUIRect Hit[2]{};
			EroPerf::Draw(G, Work, true, 1, &Draft[14], &Hit[0]);
			EroTeam::Draw(G, Work, true, &Draft[18], &Hit[1]);
			static vec2 Grab;
			for(int k = 0; Part == 2 && k < 2; k++)
			{
				int Id = k ? Target : 1 - Target;
				if(Hit[Id].w > 0 && U->MouseHovered(&Hit[Id]))
				{
					U->SetHotItem(&Keys[12 + Id]);
					if(U->MouseButtonClicked(0))
					{
						Target = Id;
						Grab = {U->MouseX() - Hit[Id].x, U->MouseY() - Hit[Id].y};
						U->SetActiveItem(&Keys[12 + Id]);
						break;
					}
				}
			}
			auto Box = Hit[Target];
			int *P = &Draft[14 + Target * 4];
			if(Box.w > 0)
			{
				if(Part == 2 && U->CheckActiveItem(&Keys[12 + Target]))
				{
					if(!U->MouseButton(0))
						U->SetActiveItem(nullptr);
					else
					{
						auto Locate = [](float X, float Width) {
							float A = 100.f * X / std::max(1.f, Width);
							int N = Grid ? 5 : 1;
							return A < 2 ? 0 : A > 98 ? 100 :
										    N * round_to_int(A / N);
						};
						P[0] = Locate(U->MouseX() - Grab.x - Work.x, Work.w - Box.w);
						P[1] = Locate(U->MouseY() - Grab.y - Work.y, Work.h - Box.h);
						VLine(Box.x, .65f);
						HLine(Box.y, .65f);
					}
				}
				for(int i = 0; i < 2; i++)
				{
					CUIRect{Box.x, Box.y + i * (Box.h - 1), Box.w, 1}.Draw(Accent, 0, 0);
					CUIRect{Box.x + i * (Box.w - 1), Box.y, 1, Box.h}.Draw(Accent, 0, 0);
				}
			}
			else
				Label(Work, Localize("Enable at least one Performance+ metric"), 11, Ink, TEXTALIGN_MC);
			if(Part == 3)
			{
			Row = Line(Body, 49);
			Slider(20 + Target * 2, Cell(Row, 0, 2), P[2], 70, 160, Localize("Scale"), "Resize the selected panel within the screen.");
			Slider(21 + Target * 2, Cell(Row, 1, 2), P[3], 15, 100, Localize("Panel opacity"), "Adjust panel fill without fading labels.");
			}
			Row = Line(Body, 27);
			if(Button(8, Cell(Row, 0, 3), Localize("Reset")))
			{
				const auto Defaults = Snapshot(true);
				for(int i = 14 + (Part == 3 ? 2 : 0); i < 22; i += 4)
				{
					Draft[i] = Defaults[i];
					Draft[i + 1] = Defaults[i + 1];
				}
			}
			if(Button(9, Cell(Row, 1, 3), Localize("Cancel"), false, SOUND_PICKUP_HEALTH))
				Draft = Snapshot();
			if(Button(10, Cell(Row, 2, 3), Localize("Save"), true, SOUND_CHAT_SERVER))
			{
				Apply(Draft, LAYOUT);
				Status = "Layout saved";
			}
			char Position[128];
			str_format(Position, sizeof(Position), "%s   ·   X %d%%    Y %d%%   ·   %s", Target ? "Team" : "Performance", P[0], P[1],
				(Target ? g_Config.m_EroTeamHud : g_Config.m_EroPerfEnabled) ? Localize("HUD enabled") : Localize("Preview only"));
			Label(Line(Body, 20), Position, 11, Muted);
			}
		}
		else if(M == 4)
		{
			CUIRect L;
			if(Folder == 102)
			{
				L = Line(Body, 29);
			if(Button(4, L, Localize("Run check"), true))
			{
				Checked = false;
				Pending = Task::Check;
				ConfirmAction = 0;
				BackupReady = false;
			}
			}
			if(Folder == 73)
			{
				L = Line(Body, 29);
			if(Button(5, Cell(L, 0, 2), Localize("Back up")))
			{
				ConfirmAction = 1;
				BackupReady = false;
			}
			if(Button(6, Cell(L, 1, 2), Localize("Restore")))
			{
				ConfirmAction = 0;
				Pending = Task::ReadBackup;
			}
			Label(Line(Body, 19), Localize("Backup covers Visual+, audio, layout and selected interface settings."), 10.5f, Muted);
			}
			if(Folder == 102)
			{
			if(Checked)
			{
				auto Result = Card(Line(Body, 40));
				Label(Result,
					Faults       ? Localize("Problem found") :
					MissingSlots ? Localize("Needs attention") :
						       Localize("All checked items passed"),
					13, Accent);
				const char *Problems[] = {"Invalid values. Review the affected module before saving.",
					"Missing scenery atlas. Restore data/ero_scenes.png from the release.",
					"Menu maps missing. Restore the data/themes folder.", "Cannot read profiles. Recover ero_profiles_112.bin from a copy.",
					"Invalid backup. Check settings and create a fresh backup.", "Market background unavailable. Select another scene.",
					"Custom preset unreadable. Review and apply your visual settings again."};
				for(int i = 0; i < 7; i++)
					if(Faults & (1 << i))
						Label(Line(Body, 21), Localize(Problems[i]), 11, Ink);
				for(int i = 0; i < 4; i++)
					if(MissingSlots & (1 << i))
					{
						char B[192];
						str_format(B, sizeof(B), Localize("PNG %02d unavailable. Import it again in Menu scenery."), i + 1);
						Label(Line(Body, 23), B, 11, Ink);
					}
			}
			else
				Label(Line(Body, 26), Localize("No checks have run yet"), 12, Muted);
			}
			if(Folder == 101)
			{
			Label(Line(Body, 22), Localize("Reset one module"), 13, Ink);
			L = Line(Body, 28);
			for(int i = 0; i < 3; i++)
				if(Button(7 + i, Cell(L, i, 3), Titles[i == 0 ? 0 : i + 1], ConfirmAction == 2 && ResetGroup == i))
				{
					ResetGroup = i;
					ConfirmAction = 2;
					BackupReady = false;
				}
			}
			if(BackupReady || ConfirmAction)
			{
				Label(Line(Body, 22),
					BackupReady        ? Localize("Restore the listed settings?") :
					ConfirmAction == 1 ? Localize("Create a backup and replace any previous copy?") :
							     Localize("Reset the selected settings?"),
					12, Accent);
				L = Line(Body, 27);
				if(Button(12, Cell(L, 0, 2), Localize("Confirm"), true, SOUND_CHAT_SERVER))
				{
					if(BackupReady)
					{
						Apply(Backup.Items[0].Data);
						Status = "Settings restored";
					}
					else if(ConfirmAction == 1)
						Pending = Task::StoreBackup;
					else
					{
						Apply(Snapshot(true), ResetGroup);
						Status = "Module reset";
					}
					ConfirmAction = 0;
					BackupReady = Checked = false;
				}
				if(Button(13, Cell(L, 1, 2), Localize("Cancel")))
				{
					ConfirmAction = 0;
					BackupReady = false;
				}
				if(BackupReady)
					Diff(Body, Backup.Items[0].Data, -1);
				else if(ConfirmAction == 2)
					Diff(Body, Snapshot(true), ResetGroup);
				else if(ConfirmAction == 1)
					for(auto &F : Fields)
					{
						char B[160];
						str_format(B, sizeof(B), "%s   ·   %d", Localize(F.Title), *F.Ptr);
						Label(Line(Body, 17), B, 11, Muted);
					}
			}
		}
		else
		{
			const char *Q = "";
			int Hits = 0;
			if(Part == 1)
			{
			auto L = Line(Body, 28);
			Search.SetEmptyText(Localize("Search guides"));
			U->DoClearableEditBox(&Search, &L, 12);
			Q = str_utf8_skip_whitespaces(Search.GetString());
			if(!*Q || str_utf8_find_nocase("Ero Audio Studio Opus", Q) || str_utf8_find_nocase(Localize("My sound packs"), Q))
			{
				++Hits;
				if(Button(111, Line(Body, 22), "Ero Audio Studio"))
				{
					Section = 8;
					Page = -1;
				}
				Label(Line(Body, 16), Localize("Choose a pack or cycle the pack beside each event. Classic restores DDNet."), 10, Ink);
				Label(Line(Body, 16), Localize("Select an event, open Folder, copy a mono .opus file there and enter its filename."), 10, Ink);
				Label(Line(Body, 16), Localize("Save a mix in an empty slot. Imported files must stay in ero-audio."), 10, Muted);
			}
			if(!*Q || str_utf8_find_nocase("Session+ Run Review Quick Return Session Recovery Map Vote Preview", Q))
			{
				++Hits;
				if(Button(110, Line(Body, 22), "Session+"))
				{
					Section = 5;
					Page = -1;
				}
				Label(Line(Body, 16), Localize("Review uses server timers and finishes. Restarts count new attempts on the same visit."), 10, Ink);
				Label(Line(Body, 16), Localize("Return is manual. Recovery restores local statistics only, never player position."), 10, Ink);
				Label(Line(Body, 16), Localize("Votes use local map names and the last 64 attempts. A dash means unavailable."), 10, Muted);
			}
			for(int i = 0; i < 5; i++)
			{
				auto Match = [&](const char *S) {
					return str_utf8_find_nocase(S, Q) || str_utf8_find_nocase(Localize(S), Q);
				};
				bool Found = !*Q || Match(Titles[i]) || Match(Summary[i]);
				for(auto S : Steps[i])
					Found |= Match(S);
				const char *Detail = Localize(Summary[i]);
				for(int j = 0; *Q && j < Count; j++)
					if((i == 1 || (i == 0 && Fields[j].Group == VISUAL) || (i == 2 && Fields[j].Group == AUDIO) ||
						   (i == 3 && Fields[j].Group == LAYOUT)) &&
						Match(Fields[j].Title))
					{
						Found = true;
						Detail = Localize(Fields[j].Title);
						break;
					}
				if(i == 2 && Match("Focus mode"))
					Found = true;
				if(i == 0)
					for(auto S : VisualNames)
						Found |= Match(S);
				if(i == 1)
					for(auto S : ProfileNames)
						Found |= Match(S);
				if(i == 1 && Match("Rename duplicate delete save profile"))
					Found = true;
				if(i == 4 && Match("Backup diagnostics reset backgrounds"))
					Found = true;
				if(i == 3 && Match("Grid"))
					Found = true;
				if(!Found)
					continue;
				Hits++;
				auto Row = Line(Body, 51);
				if(Button(10 + i, Row, nullptr))
				{
					Section = 6 + i;
					Page = -1;
				}
				Row.Margin(7, &Row);
				Label(Line(Row, 16), Titles[i], 12, Accent);
				Label(Row, Detail, 10.5f, Ink);
			}
			}
			if(Part == 1 && (!*Q || str_utf8_find_nocase("Ero Motion", Q) || str_utf8_find_nocase(Localize("Motion speed"), Q) || str_utf8_find_nocase(Localize("Interface animations"), Q)))
			{
				++Hits;
				auto Row = Line(Body, 78);
				Row.Margin(7, &Row);
				Label(Line(Row, 16), "Ero Motion 2.0", 12, Accent);
				Label(Line(Row, 15), Localize("Standard at 100% is recommended and enabled by default."), 10, Ink);
				Label(Line(Row, 15), Localize("Off is instant. Minimal is quick. Expressive staggers menu buttons."), 10, Ink);
				Label(Row, Localize("Higher speed shortens UI transitions. FPS impact is unknown."), 10, Muted);
			}
			auto Topic = [&](int Id, const char *) {
				return Part == Id + 2 || (Part == 1 && *Q);
			};
			if(!*Q || str_utf8_find_nocase(Localize("Search all players by nickname"), Q) || str_utf8_find_nocase("Ero Friends", Q) || str_utf8_find_nocase(Localize("All friends"), Q) || str_utf8_find_nocase(Localize("Recent players"), Q) || str_utf8_find_nocase(Localize("Favorites"), Q))
			{
				++Hits;
				if(Topic(0, "Ero Friends"))
				{
					auto Row = Line(Body, 99);
					if(Button(15, Row, nullptr))
					{
						Section = 12;
						Page = -1;
					}
					Row.Margin(7, &Row);
					Label(Line(Row, 16), "Ero Friends", 12, Accent);
					Label(Line(Row, 15), Localize("Type any nickname in the heart panel. Exact matches come first."), 11, Ink);
					Label(Line(Row, 15), Localize("Search ignores filters and uses available lists only. No offline lookup."), 11, Ink);
					Label(Line(Row, 15), Localize("A match in the browser does not verify identity."), 11, Ink);
					Label(Row, Localize("Local search starts after 150 ms. No requests while typing."), 10, Muted);
				}
			}
			if(!*Q || str_utf8_find_nocase(Localize("Ero Gores Mode"), Q) || str_utf8_find_nocase(Localize("Wheel: hammer / gun · 90 ms guard"), Q) || str_utf8_find_nocase("Ero Gores Mode Gores 2.2 Performance+ Benchmark Profiler Diagnostics+ BlackBox Smart Advisor Smart Optimizer ero_why_lag", Q) || str_utf8_find_nocase(Localize("Optimizer"), Q) || str_utf8_find_nocase(Localize("Benchmark"), Q) || str_utf8_find_nocase(Localize("Profiler"), Q))
			{
				++Hits;
				if(Topic(1, "Performance"))
				{
					auto Row = Line(Body, 286);
					if(Button(16, Row, nullptr))
					{
						Section = 3;
						Page = -1;
					}
					Row.Margin(7, &Row);
					Label(Line(Row, 16), "Performance", 12, Accent);
					Label(Line(Row, 15), Localize("Input · Gores 2.2: left click hits once with the hammer, then selects the gun."), 10, Ink);
					Label(Line(Row, 15), Localize("Separate wheel mode: hammer / gun, 90 ms guard. Both modes default off."), 10, Muted);
					Label(Line(Row, 15), Localize("Offline UI test. Three passes, each with 2 s warm-up and 8 s sampling."), 10.5f, Ink);
					Label(Line(Row, 15), Localize("Profiler is off by default. Enable briefly to locate CPU-side costs."), 10.5f, Ink);
					Label(Line(Row, 15), Localize("BlackBox and alerts default off. Enable to review spikes in RAM."), 10, Ink);
					Label(Line(Row, 15), Localize("Use ero_why_lag for the last 30 s. Causes are estimates."), 10, Ink);
					Label(Line(Row, 15), Localize("Stop to review up to eight 1 s windows. Capture adds overhead."), 10, Muted);
					Label(Line(Row, 15), Localize("Optimizer: Balanced preview only. Confirm offline to change settings."), 10, Ink);
					Label(Line(Row, 15), Localize("FPS caps: Competitive 240, Balanced 144, Quality unlimited, Low-End 60."), 10, Ink);
					Label(Line(Row, 15), Localize("Try a sustainable cap. VSync and update limits still apply. Gains unknown."), 10, Ink);
					Label(Line(Row, 15), Localize("Diagnostics+: select a 100 ms window within 120 s. Local RAM only."), 10, Ink);
					Label(Line(Row, 15), Localize("Only changed ping values count. Old samples expire."), 10, Ink);
					Label(Line(Row, 15), Localize("Advisor explains the selected event. Confidence rates the pattern, not the cause."), 10, Ink);
					Label(Line(Row, 15), Localize("Try one change at a time after the run. Compare on the same map."), 10, Ink);
					Label(Line(Row, 15), Localize("Copy shares no names or addresses. Confidence is an estimate."), 10, Ink);
					Label(Row, Localize("Undo restores the last change after normal exit. Manual edits take priority."), 10, Muted);
				}
			}
			if(!*Q || str_utf8_find_nocase("Market TeeData Studio PNG .eropack", Q) || str_utf8_find_nocase(Localize("Collections"), Q) || str_utf8_find_nocase(Localize("Library"), Q) || str_utf8_find_nocase(Localize("Downloads"), Q))
			{
				++Hits;
				if(Topic(2, "Market 3.0"))
				{
					auto Row = Line(Body, 119);
					Row.Margin(6, &Row);
					Label(Line(Row, 17), "Market 3.0", 12, Accent);
					Label(Line(Row, 16), Localize("Library searches local PNGs by name or author, even offline."), 10, Ink);
					Label(Line(Row, 16), Localize("Refresh after adding files. Open a card to try it in Studio."), 10, Ink);
					Label(Line(Row, 16), Localize("Downloads: retry, clear cache or cycle its limit. Zero disables caching."), 10, Ink);
					Label(Line(Row, 16), Localize("Collections save appearance and Profiles+ visuals. Apply separately."), 10, Ink);
					Label(Line(Row, 16), Localize("Preview .eropack before importing. Restore returns the previous slot."), 10, Ink);
				}
			}
			if(!*Q || str_utf8_find_nocase("Ero Chat+ Translation Chat cursor ero_chat_cursor LibreTranslate Ctrl+T Ctrl+Enter", Q) ||
				str_utf8_find_nocase(Localize("Chat translation"), Q))
			{
				++Hits;
				if(Topic(3, Localize("Chat translation")))
				{
					auto Row = Line(Body, 140);
					Row.Margin(6, &Row);
					Label(Line(Row, 17), Localize("Chat translation"), 12, Accent);
					Label(Line(Row, 16), Localize("Bind Chat cursor in Controls. Right-click a line, scroll with the wheel, Esc to exit."), 10, Ink);
					Label(Line(Row, 16), Localize("Choose a trusted LibreTranslate server in Ero Chat+. Consent lasts for this session."), 10, Ink);
					Label(Line(Row, 16), Localize("The server detects the language. Choose separate targets for chat and drafts."), 10, Ink);
					Label(Line(Row, 16), Localize("Ctrl+T in chat translates the latest public message. The original stays below it."), 10, Ink);
					Label(Line(Row, 16), Localize("Enter previews a translation. Ctrl+Enter posts it. Esc returns to the draft."), 10, Ink);
					Label(Line(Row, 16), Localize("Only public player messages are translated. Never include secrets in a draft."), 10, Muted);
				}
			}
			if(!*Q || str_utf8_find_nocase("Network Monitor 2.0 Latency Benchmark Regional Profiles RTT Jitter", Q) ||
				str_utf8_find_nocase(Localize("Regional Profiles · save current network settings"), Q) || str_utf8_find_nocase(Localize("Network"), Q))
			{
				++Hits;
				if(Topic(4, "Network Monitor 2.0  /  Latency Benchmark"))
				{
					auto Row = Line(Body, 122);
					Row.Margin(6, &Row);
					Label(Line(Row, 17), "Network Monitor 2.0  /  Latency Benchmark", 12, Accent);
					Label(Line(Row, 16), Localize("Open Performance → Network Monitor to see existing measurements."), 10, Ink);
					Label(Line(Row, 16), Localize("RTT uses a verified reply. Jitter tracks changes in reported ping."), 10, Ink);
					Label(Line(Row, 16), Localize("Run each profile for 30 s. Compare average and peak packet age under similar conditions."), 10, Ink);
					Label(Line(Row, 16), Localize("The table shows mean jitter and margin. Prediction does not measure input latency."), 10, Ink);
					Label(Line(Row, 16), Localize("Review the slot, then confirm. Regions never switch automatically."), 10, Muted);
				}
			}
			if(!*Q || str_utf8_find_nocase("AntiPing Evolution Auto Margin Smart Smoothing Jitter Control Prediction Recovery Hook Stability Responsive Adaptive RTT", Q) || str_utf8_find_nocase(Localize("RTT is round-trip time. Jitter describes its variation."), Q))
			{
				++Hits;
				if(Topic(5, "Gameplay  /  AntiPing"))
				{
					auto Row = Line(Body, 178);
					Row.Margin(6, &Row);
					Label(Line(Row, 17), "Gameplay  /  AntiPing", 12, Accent);
					Label(Line(Row, 16), Localize("Responsive: up to 16 units and 40 ms. Large corrections can look sharper."), 10, Ink);
					Label(Line(Row, 16), Localize("Adaptive: up to 20 units and 65 ms. Repeated jitter gets more smoothing."), 10, Ink);
					Label(Line(Row, 16), Localize("Smart Smoothing affects other players only. The hook follows the rendered tee."), 10, Ink);
					Label(Line(Row, 16), Localize("Jitter Control 2.0 distinguishes single spikes from repeated instability."), 10, Ink);
					Label(Line(Row, 16), Localize("Recovery ends within 65 ms of the last correction. Teleports reset it."), 10, Ink);
					Label(Line(Row, 16), Localize("Auto Margin 2.1 ignores isolated spikes. Manual restores the saved margin."), 10, Ink);
					Label(Line(Row, 16), Localize("RTT is round-trip time. Jitter describes its variation."), 10, Ink);
					Label(Line(Row, 16), Localize("Prediction Offset is visual lead. Extra margin can add latency."), 10, Muted);
				}
			}
			if(!*Q || str_utf8_find_nocase("Input+ Offline Input Tester Debounce Smart Tooltips Fast Smooth Adaptive Custom Snap Tap Subtick Aiming Prediction Offset", Q) || str_utf8_find_nocase(Localize("Offline Input Tester"), Q) || str_utf8_find_nocase(Localize("Smart Tooltips"), Q) || str_utf8_find_nocase(Localize("Movement"), Q))
			{
				++Hits;
				if(Topic(6, "Gameplay  /  Input"))
				{
					auto Row = Line(Body, 140);
					Row.Margin(6, &Row);
					Label(Line(Row, 17), "Gameplay  /  Input", 12, Accent);
					Label(Line(Row, 16), Localize("Profiles set the Fast Input offset. Classic uses the original setting."), 10, Ink);
					Label(Line(Row, 16), Localize("Filter held-key repeats only. A release always permits a new press."), 10, Ink);
					Label(Line(Row, 16), Localize("Subtick 2.0 captures manual aim. Snap Tap delay applies only while both directions are held."), 10, Ink);
					Label(Line(Row, 16), Localize("Adaptive: 8–20 ms using prediction time, packet age and available jitter."), 10, Ink);
					Label(Line(Row, 16), Localize("Offline Input Tester measures UI dispatch only. Prediction Offset is visual lead."), 10, Ink);
					Label(Line(Row, 16), Localize("Hover over a profile for help. Smart Tooltips can be switched off in Input+."), 10, Muted);
				}
			}
			if(!Hits)
				Label(Line(Body, 25), Localize("No results"), 12, Muted);
		}
		CUIRect Full = R;
		Full.h = Body.y - R.y;
		Scroll.AddRect(Full);
		const float PanelTime = MotionSeconds(g_Config.m_EroTransitions, .18f);
		if(PanelTime > 0 && Now - Start < PanelTime)
			Bounds.Draw(T.m_Back.WithAlpha(.55f * (1.f - float((Now - Start) / PanelTime))), 0, 0);
		Scroll.End();
		EroMemory::Set(48 + M, Help);
		EroMemory::Set(46, Grid, true);
		EroMemory::Values[EroMemory::HUD_TARGET] = Target;
		static const char *LastTip = nullptr;
		static double TipStart = 0;
		if(Tip != LastTip)
		{
			LastTip = Tip;
			TipStart = Now;
		}
		if(Tip)
		{
			CUIRect Box = Bounds;
			Box.w = std::min(Bounds.w, 425.f);
			Box.h = 32;
			Box.x = std::clamp(U->MouseX() - Box.w * .7f, Bounds.x, Bounds.x + Bounds.w - Box.w);
			Box.y = U->MouseY() + 45 < Bounds.y + Bounds.h ? U->MouseY() + 11 : U->MouseY() - 40;
			float Alpha = g_Config.m_EroTransitions ? std::clamp(float((Now - TipStart) / MotionSeconds(g_Config.m_EroTransitions, .15f)), 0.f, 1.f) : 1.f;
			Box.Draw(Raised.WithAlpha(Alpha), IGraphics::CORNER_ALL, 6);
			Box.VMargin(7, &Box);
			Label(Box, Tip, 11, Ink.WithAlpha(Alpha), TEXTALIGN_MC);
		}
		Text->TextColor(Old);
		Enter = false;
	}
}
