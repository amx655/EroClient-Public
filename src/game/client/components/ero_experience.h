#ifndef GAME_CLIENT_COMPONENTS_ERO_EXPERIENCE_H
#define GAME_CLIENT_COMPONENTS_ERO_EXPERIENCE_H
#include "ero_motion.h"
#include <engine/shared/config.h>
#include <game/client/ui_rect.h>
#include <array>
class CGameClient;
namespace EroExperience
{
	enum EFeedback { CLICK, TOGGLE, TAB, CONFIRM, BACK, NOTICE, WARNING };
	using CVisualValues = std::array<int, 8>;
	CVisualValues CollectionVisuals();
	bool ValidVisuals(const CVisualValues &Visuals);
	void ApplyVisuals(const CVisualValues &Visuals);
	void Feedback(EFeedback Type);
	void KeySound(CGameClient *G);
	void AudioShutdown(CGameClient *G);
	void Init(CGameClient *G);
	void Update(CGameClient *G, bool Shutdown = false);
	void Open(int Section);
	void Draw(CGameClient *G, CUIRect R, int &Section, int Folder, bool ResetNow, const char *pSectionIcon, const char *pSectionTitle);
	void Cue(CGameClient *G, int Sound, bool Alert = false, bool Test = false);
	// Only visual interpolation uses this duration. Actions are always immediate.
	inline float MotionSeconds(int Level, float Balanced)
	{
		return EroMotion::Seconds(Level, Balanced, g_Config.m_EroMotionSpeed);
	}
	inline bool Quiet = false;
}
#endif
