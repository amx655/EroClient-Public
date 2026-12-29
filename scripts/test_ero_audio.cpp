#include <game/client/components/ero_audio.h>

#include <cassert>

int main()
{
	using namespace EroAudio;
	static_assert(Variants(Imported) == 1 && !HasKeys(Imported) && !HasKeys(0));
	assert(ValidFile("clip_3-OK.opus"));
	for(const char *p : {"", ".opus", "../a.opus", "Con.opus", "LPT9.opus", "nul.opus", "a\\b.opus", "x:y.opus", "x.opus.cfg", "12345678901234567890123456789012345.opus"})
		assert(!ValidFile(p));
	assert(!Supported(-1) && !Supported(SOUND_MENU) && !Supported(SOUND_CHAT_HIGHLIGHT));
	int Events = 0;
	for(int i = 0; i < Count; ++i)
	{
		Events += Supported(i);
		assert(Mixes[0].m_aSources[i].m_Pack == 0);
	}
	assert(Events == 37);
	for(int p = 1; p <= 5; ++p)
	{
		Mixes[0].Select(p);
		assert(Mixes[0].m_Interface == (p == Competitive ? 0 : p));
		assert(Variants(p) == (p == Competitive ? 3 : 4));
		Mixes[p] = Mixes[0];
		Mixes[0].Select(0);
		for(int i = 0; i < Count; ++i)
		{
			assert(Mixes[p].m_aSources[i].m_Pack == (Supported(i) ? p : 0));
			assert(Mixes[0].m_aSources[i].m_Pack == 0);
		}
	}
	Mixes[1].m_aSources[SOUND_PLAYER_JUMP] = CSource{Imported, "jump.opus"};
	Mixes[0] = Mixes[1];
	Mixes[1] = {};
	assert(Mixes[0].m_aSources[SOUND_GUN_FIRE].m_Pack == 1);
	assert(Mixes[0].m_aSources[SOUND_PLAYER_JUMP].m_Pack == Imported);
	Mixes[0].Select(0);
	assert(!Mixes[0].m_aSources[SOUND_PLAYER_JUMP].m_aFile[0]);
}
