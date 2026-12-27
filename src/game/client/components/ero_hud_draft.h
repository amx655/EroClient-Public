#ifndef GAME_CLIENT_COMPONENTS_ERO_HUD_DRAFT_H
#define GAME_CLIENT_COMPONENTS_ERO_HUD_DRAFT_H

#include "ero_settings_memory.h"
#include "ero_widgets.h"

namespace EroWidgets
{
	// A versioned snapshot in settings memory, never a live widget config.
	inline constexpr int DraftVersion = 1;
	static_assert(EroMemory::COUNT - EroMemory::HUD_DRAFT == 3 + Count * 7 + 15);

	inline bool HasDraft()
	{
		return EroMemory::Values[EroMemory::HUD_DRAFT] == DraftVersion;
	}

	inline void ClearDraft()
	{
		std::fill(EroMemory::Values.begin() + EroMemory::HUD_DRAFT, EroMemory::Values.end(), 0);
	}

	inline void TransferDraft(bool Read)
	{
		int Pos = EroMemory::HUD_DRAFT + 1;
		auto Field = [&](int &Value, int Min, int Max) {
			auto &Stored = EroMemory::Values[Pos++];
			if(Read)
				Value = std::clamp(Stored, Min, Max);
			else
				Stored = Value;
		};
		Field(Selected, 0, Count - 1);
		Field(Locks, 0, (1 << Count) - 1);
		for(int i = 0; i < Count; ++i)
		{
			auto &D = Draft[i];
			const bool Chat = i == 13;
			Field(D.Enabled, 0, 1);
			Field(D.X, 0, Chat ? 4096 : 100);
			Field(D.Y, 0, Chat ? 600 : 100);
			Field(D.Scale, Chat ? 8 : PanelWidget(i) ? 70 : 50, Chat ? 24 : PanelWidget(i) ? 160 : 200);
			Field(D.Opacity, Chat ? 0 : PanelWidget(i) ? 15 : 10, 100);
			Field(D.Color, 0, 5);
			Field(D.Style, 0, 2);
		}
		auto &P = EroChat::Preview;
		Field(P.m_Width, 120, 1200);
		Field(P.m_Height, 90, 570);
		Field(P.m_Anchor, 0, 3);
		Field(P.m_Panel, 0, 100);
		Field(P.m_Radius, 0, 24);
		Field(P.m_Input, 0, 100);
		Field(P.m_Gap, 0, 20);
		Field(P.m_Nick, 0, 5);
		Field(P.m_Body, 0, 5);
		Field(P.m_Mention, 0, 5);
		Field(P.m_Outline, 0, 3);
		Field(P.m_Stroke, 0, 5);
		Field(P.m_Limit, 1, 64);
		Field(P.m_Hold, 1, 60);
		Field(P.m_Fade, 1, 100);
	}

	inline void RememberDraft()
	{
		if(!Editing)
			return;
		EroChat::CAppearance Saved;
		Saved.Load();
		bool Changed = Locks != g_Config.m_EroHudLocks || !(Saved == EroChat::Preview);
		for(int i = 0; !Changed && i < Count; ++i)
		{
			const auto &W = Items[i];
			const auto &D = Draft[i];
			Changed = D.Enabled != W.Enabled || D.X != W.X || D.Y != W.Y || D.Scale != W.Scale ||
				D.Opacity != W.Opacity || D.Color != W.Color || D.Style != W.Style;
		}
		if(Changed)
		{
			TransferDraft(false);
			EroMemory::Values[EroMemory::HUD_DRAFT] = DraftVersion;
		}
	}

	inline void Suspend()
	{
		RememberDraft();
		Finish(false);
	}

	inline void RestoreDraft()
	{
		if(HasDraft())
		{
			Begin();
			TransferDraft(true);
		}
	}
}
#endif
