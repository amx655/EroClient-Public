#ifndef ENGINE_SHARED_ERO_TYPOGRAPHY_H
#define ENGINE_SHARED_ERO_TYPOGRAPHY_H

#include <engine/shared/config.h>
#include <base/str.h>

namespace EroType
{
enum ERole
{
	INTERFACE, CHAT, NAMES, HUD, FPS, PING, SPEED, TIMER, COUNT
};

// Text layout and drawing run on the client thread. Nested numeric styles
// inherit HUD when no explicit face is configured.
inline ERole Role = INTERFACE;
struct CScope
{
	ERole m_Previous = Role;
	explicit CScope(ERole Next) { Role = Next; }
	~CScope() { Role = m_Previous; }
};

inline char *Face(int Id)
{
	char *apFaces[] = {g_Config.m_EroFontUi, g_Config.m_EroFontChat, g_Config.m_EroFontNames, g_Config.m_EroFontHud,
		g_Config.m_EroFontFps, g_Config.m_EroFontPing, g_Config.m_EroFontSpeed, g_Config.m_EroFontTimer};
	return apFaces[Id];
}

inline unsigned Revision = 0;
inline bool Sync()
{
	static char s_aaFaces[COUNT][255] = {};
	static int s_Tracking = 0, s_Leading = 0, s_Snap = 0;
	bool Changed = s_Tracking != g_Config.m_EroTracking || s_Leading != g_Config.m_EroLeading || s_Snap != g_Config.m_EroFontSnap;
	for(int i = 0; i < COUNT; ++i)
	{
		if(str_comp(s_aaFaces[i], Face(i)) == 0)
			continue;
		str_copy(s_aaFaces[i], Face(i));
		Changed = true;
	}
	if(Changed)
	{
		s_Tracking = g_Config.m_EroTracking;
		s_Leading = g_Config.m_EroLeading;
		s_Snap = g_Config.m_EroFontSnap;
		++Revision;
	}
	return Changed;
}
}
#endif
