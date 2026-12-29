#ifndef GAME_CLIENT_COMPONENTS_ERO_BACKGROUNDS_H
#define GAME_CLIENT_COMPONENTS_ERO_BACKGROUNDS_H
#include <game/client/ui_rect.h>
class CGameClient;
class IGraphics;
namespace EroBg
{
	inline bool Fullscreen = false;
	// Keep the saved scene numbers and favorite bits of Market and imported PNGs.
	inline constexpr bool Landscape(int Id) { return Id >= 7 && Id <= 14; }
	inline constexpr bool BuiltIn(int Id) { return (Id >= 0 && Id < 4) || Landscape(Id); }
	inline bool PhotoSlot(int Id) { return Id >= 15 && Id <= 18; }
	inline constexpr const char *Maps[] = {"heavens", "jungle", "winter"};
	// Single pending operation, consumed by the next UI update before rendering.
	enum class ETask
	{
		NONE,
		IMPORT,
		REMOVE,
		MAP
	};
	inline ETask Pending = ETask::NONE;
	inline int PendingSlot = -1;
	inline char PendingPath[4096] = {};
	inline int ImportResult = 0;
	void Update(CGameClient *G);
	void Tick(CGameClient *G);
	void DrawLogo(IGraphics *pGraphics, float CenterX, float Y, float Size);
	void Init(CGameClient *G);
	void Shutdown(CGameClient *G);
	const char *Name(int Id);
	bool Available(int Id);
	void Select(int Id);
	void Draw(CGameClient *G, CUIRect R, int Id, bool Thumb = false, bool Preview = false);
	bool Import(CGameClient *G, int Slot, const char *Path);
	void Remove(CGameClient *G, int Id);
	void Save();
	bool Choose(char *Path, int Size);
}
#endif
