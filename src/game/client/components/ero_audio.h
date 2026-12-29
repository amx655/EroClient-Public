#ifndef GAME_CLIENT_COMPONENTS_ERO_AUDIO_H
#define GAME_CLIENT_COMPONENTS_ERO_AUDIO_H

#include <generated/protocol.h>

#include <array>
#include <cstring>

class CGameClient;
class IConfigManager;
class IConsole;

namespace EroAudio
{
	constexpr int Count = SOUND_MENU;
	constexpr int Imported = 6;
	// Keep the historical numeric slots for Classic, Competitive and local imports.
	constexpr int Competitive = 3;
	constexpr const char *Packs[] = {"Classic", "A · Ceramic", "B · Magnetic", "Competitive", "C · Soft Body", "D · Soft Tap"};
	constexpr const char *Dirs[] = {"", "ceramic", "magnetic", "competitive", "softbody", "softtap"};
	constexpr bool HasKeys(int Pack) { return Pack > 0 && Pack < Imported && Pack != Competitive; }
	constexpr int Variants(int Pack) { return Pack == Imported ? 1 : Pack == Competitive ? 3 : 4; }
	static_assert(std::size(Packs) == Imported && std::size(Dirs) == Imported);
	inline bool Supported(int Id)
	{
		return Id >= 0 && Id < Count && (Id < SOUND_CHAT_SERVER || Id > SOUND_CHAT_HIGHLIGHT);
	}

	struct CSource
	{
		int m_Pack = 0;
		char m_aFile[40]{};
		bool operator==(const CSource &) const = default;
	};
	struct CMix
	{
		char m_aName[48]{};
		int m_Interface = 0;
		std::array<CSource, Count> m_aSources{};
		void Select(int Pack)
		{
			m_Interface = HasKeys(Pack) ? Pack : 0;
			for(int i = 0; i < Count; ++i)
				if(Supported(i))
					m_aSources[i] = CSource{Pack};
		}
	};
	inline bool ValidFile(const char *pFile)
	{
		const size_t N = std::strlen(pFile);
		if(N <= 5 || N >= sizeof(CSource::m_aFile) || std::strcmp(pFile + N - 5, ".opus"))
			return false;
		for(size_t i = 0; i < N - 5; ++i)
		{
			const char C = pFile[i];
			if(!(C >= 'a' && C <= 'z') && !(C >= 'A' && C <= 'Z') && !(C >= '0' && C <= '9') && C != '-' && C != '_')
				return false;
		}
		// Windows device aliases remain reserved even with an extension.
		char aPrefix[4]{};
		for(size_t i = 0; i < 3 && i < N - 5; ++i)
			aPrefix[i] = char(pFile[i] >= 'a' && pFile[i] <= 'z' ? pFile[i] - 32 : pFile[i]);
		if(N == 8 && (!std::strcmp(aPrefix, "CON") || !std::strcmp(aPrefix, "PRN") || !std::strcmp(aPrefix, "AUX") || !std::strcmp(aPrefix, "NUL")))
			return false;
		return !(N == 9 && pFile[3] >= '0' && pFile[3] <= '9' && (!std::strcmp(aPrefix, "COM") || !std::strcmp(aPrefix, "LPT")));
	}
	// Slot zero is the independent current selection. Presets store no PCM.
	inline std::array<CMix, 9> Mixes{};
	inline bool Dirty = false, Busy = false, Ready = false;
	inline int Failed = -1;
	void Register(IConsole *pConsole, IConfigManager *pManager);
	void Shutdown(CGameClient *pGame);
	void Preview(CGameClient *pGame, int Id, bool All);
	bool PlayingSequence();
	void StopPreview(CGameClient *pGame);
	void KeepPreview();
	void InitCues(CGameClient *pGame);
	int InterfaceSample(int Fallback);
	void Audition(CGameClient *pGame, int Pack);
	void OpenFolder(CGameClient *pGame);
}
#endif
