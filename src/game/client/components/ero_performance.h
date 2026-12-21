#ifndef GAME_CLIENT_COMPONENTS_ERO_PERFORMANCE_H
#define GAME_CLIENT_COMPONENTS_ERO_PERFORMANCE_H
#include <game/client/ui_rect.h>
class CGameClient;
namespace EroPerf
{
	// Existing HUD draw calls report their bounds in the 600-unit UI space.
	inline CUIRect s_TeamBounds{}, s_PerfBounds{};
	enum
	{
		FPS = 1,
		PING = 2,
		FRAME = 4,
		AVERAGE = 8,
		LOW = 16,
		SPIKES = 32,
		GRAPH = 64
	};
	void Draw(CGameClient *G, CUIRect Area, bool Preview, float Fade = 1.f, const int *Layout = nullptr, CUIRect *Bounds = nullptr);
}
#endif
