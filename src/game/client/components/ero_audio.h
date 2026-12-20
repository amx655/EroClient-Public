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
	constexpr const char *Packs[] = {"Classic", "Sakura", "Flow", "Competitive", "Midnight", "Crystal"};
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
		std::array<CSource, Count> m_aSources{};
		void Select(int Pack)
		{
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
	void OpenFolder(CGameClient *pGame);
}
#endif
