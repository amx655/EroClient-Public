#include <engine/client/sound_mix.h>
#include <game/client/components/ero_audio.h>

#include <cassert>

int main()
{
	using namespace EroAudio;
	assert(SoundMix::Pan(.5f, 1, 0) == 0.f);
	assert(SoundMix::Pan(.5f, 1, 100) > SoundMix::Pan(.5f, 0, 100));
	assert(SoundMix::Pan(.5f, 2, 100) < SoundMix::Pan(.5f, 0, 100));
	assert(SoundMix::Clamp(INT64_C(32767) * 255 * 256 * 100) == 32767);
	assert(SoundMix::Clamp(-INT64_C(32768) * 255 * 256 * 100) == -32768);
	SoundMix::CPeak Peak;
	const float Loud = 256.f * 32768.f;
	const float Gain = Peak.Gain(0.f, -Loud, 26000.f, 32500.f, .001f);
	assert(Gain * Loud <= 32500.f && Gain * Loud >= 26000.f);
	const float Recovery = Peak.Gain(1.f, 1.f, 26000.f, 32500.f, .001f);
	assert(Recovery > Gain && Recovery < 1.f);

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
