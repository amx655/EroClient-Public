#ifndef ENGINE_SHARED_ERO_CONNECT_H
#define ENGINE_SHARED_ERO_CONNECT_H
#include <base/time.h>

#include <engine/shared/config.h>

namespace EroConnect
{
	inline bool Kog = false;
	// Keep the normal search and saved filter presets untouched while KoG is selected.
	inline char KogQuery[sizeof(g_Config.m_BrFilterString)]{};
	inline const char *Query() { return Kog ? KogQuery : g_Config.m_BrFilterString; }
	inline int Attempts = 0;
	inline int64_t Deadline = 0;
	inline void Reset()
	{
		Attempts = 0;
		Deadline = 0;
	}
	// The legacy default (120) was unused in EroClient. Keep existing retry
	// intervals until the user edits the unified timeout.
	inline int Delay()
	{
		return g_Config.m_ClReconnectTimeout == 120 ? g_Config.m_EroRetryDelay : g_Config.m_ClReconnectTimeout;
	}
	// Snapshot only the transport-confirmed loss of an established session.
	inline bool TimeoutNotice = false;
	inline int64_t Schedule(bool LocalLoss, bool WasPlaying)
	{
		TimeoutNotice = LocalLoss && WasPlaying;
		Deadline = 0;
		if(!LocalLoss || (!WasPlaying && !Attempts) || !g_Config.m_EroReconnect || Delay() <= 0 || Attempts >= g_Config.m_EroRetryLimit)
		{
			Reset();
			return 0;
		}
		return time_get() + time_freq() * Delay();
	}
}
#endif
