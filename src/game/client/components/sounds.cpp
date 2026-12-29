#include "ero_experience.h"
/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */

#include "sounds.h"

#include <base/mem.h>
#include <base/time.h>

#include <engine/engine.h>
#include <engine/shared/config.h>
#include <engine/sound.h>

#include <generated/client_data.h>

#include <game/client/components/camera.h>
#include <game/client/components/menus.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include "ero_audio.h"

#include <base/io.h>
#include <base/str.h>
#include <engine/config.h>
#include <engine/console.h>
#include <engine/storage.h>
#include <opusfile.h>

namespace EroAudio
{
	void Register(IConsole *pConsole, IConfigManager *pManager)
	{
		pConsole->Register("ero_audio_mix_v1", "i[slot] s[sources] s[name] ?i[interface]", CFGFLAG_CLIENT, [](IConsole::IResult *p, void *) {
			const int Slot = p->GetInteger(0);
			const char *pCodes = p->GetString(1);
			const char *pName = p->GetString(2);
			if(Slot < 0 || Slot >= int(Mixes.size()) || str_length(pCodes) != Count || !str_utf8_check(pName))
				return;
			CMix Mix;
			if(Slot)
			{
				str_copy(Mix.m_aName, pName);
				str_sanitize_cc(Mix.m_aName);
			}
			for(int i = 0; i < Count; ++i)
			{
				const int Pack = pCodes[i] - '0';
				if(Pack < 0 || Pack >= Imported || (Pack && !Supported(i)))
					return;
				Mix.m_aSources[i].m_Pack = Pack;
			}
			const int Interface = p->NumArguments() > 3 ? p->GetInteger(3) : 0;
			Mix.m_Interface = HasKeys(Interface) ? Interface : 0;
			Dirty |= Slot == 0 && (Mixes[Slot].m_aSources != Mix.m_aSources || Mixes[Slot].m_Interface != Mix.m_Interface);
			Mixes[Slot] = Mix;
		}, nullptr, "Restore local sound choices");
		pConsole->Register("ero_audio_file_v1", "i[slot] i[event] s[file]", CFGFLAG_CLIENT, [](IConsole::IResult *p, void *) {
			const int Slot = p->GetInteger(0), Id = p->GetInteger(1);
			if(Slot < 0 || Slot >= int(Mixes.size()) || !Supported(Id) || !ValidFile(p->GetString(2)))
				return;
			auto &Source = Mixes[Slot].m_aSources[Id];
			Source.m_Pack = Imported;
			str_copy(Source.m_aFile, p->GetString(2));
			Dirty |= Slot == 0;
		}, nullptr, "Restore local Opus file");
		pManager->RegisterCallback([](IConfigManager *pConfig, void *) {
			for(int Slot = 0; Slot < int(Mixes.size()); ++Slot)
			{
				const auto &Mix = Mixes[Slot];
				if(Slot && !Mix.m_aName[0])
					continue;
				char aCodes[Count + 1]{}, aName[100], aLine[256];
				char *pDst = aName;
				str_escape(&pDst, Slot ? Mix.m_aName : "current", aName + sizeof(aName));
				for(int i = 0; i < Count; ++i)
				{
					const int Pack = Mix.m_aSources[i].m_Pack;
					aCodes[i] = char('0' + (Pack == Imported ? 0 : Pack));
				}
				str_format(aLine, sizeof(aLine), "ero_audio_mix_v1 %d %s \"%s\" %d", Slot, aCodes, aName, Mix.m_Interface);
				pConfig->WriteLine(aLine);
				for(int i = 0; i < Count; ++i)
				{
					if(Mix.m_aSources[i].m_Pack != Imported)
						continue;
					str_format(aLine, sizeof(aLine), "ero_audio_file_v1 %d %d %s", Slot, i, Mix.m_aSources[i].m_aFile);
					pConfig->WriteLine(aLine);
				}
			}
		}, nullptr);
	}

	struct CBank
	{
		CDataSound m_aSounds[4]{};
		int m_Num = 0;
		void Release(ISound *pSound)
		{
			while(m_Num)
				pSound->UnloadSample(m_aSounds[--m_Num].m_Id);
		}
	};
	static std::array<CBank, Count> s_aBanks;
	static CDataSoundset s_aSets[Count]{};
	static CMix s_Loaded;
	static CDataSoundset *Set(int Id)
	{
		return Supported(Id) && s_aBanks[Id].m_Num ? &s_aSets[Id] : &g_pData->m_aSounds[Id];
	}

	// Check the very same bounded bytes the engine will decode. Reject chained
	// streams and impossible durations before the decoder allocates a PCM buffer.
	static bool Validate(const unsigned char *pData, int Size)
	{
		int Error;
		auto *pFile = op_open_memory(pData, Size, &Error);
		if(!pFile)
			return false;
		const auto Frames = op_pcm_total(pFile, -1);
		bool Ok = op_link_count(pFile) == 1 && op_channel_count(pFile, 0) == 1 &&
			Frames >= 480 && Frames <= 48000 && op_raw_total(pFile, -1) == Size;
		int Total = 0;
		opus_int16 aBuffer[960];
		while(Ok)
		{
			const int Read = op_read(pFile, aBuffer, 960, nullptr);
			if(!Read)
				break;
			if(Read < 0 || (Total += Read) > Frames)
				Ok = false;
		}
		op_free(pFile);
		return Ok && Total == Frames;
	}

	struct CLoad final : public IJob
	{
		ISound *m_pSound;
		IStorage *m_pStorage;
		CMix m_Target = Mixes[0];
		std::array<CBank, Count> m_aNew{};
		bool m_aChanged[Count]{};
		int m_Failed = -1;
		explicit CLoad(CGameClient *pGame) :
			m_pSound(pGame->Sound()), m_pStorage(pGame->Storage())
		{
			for(int i = 0; i < Count; ++i)
				m_aChanged[i] = Supported(i) && (m_Target.m_aSources[i] != s_Loaded.m_aSources[i] || m_Target.m_aSources[i].m_Pack == Imported);
		}
		int Load(const CSource &Source, int Id, int Variant, unsigned char *pBuffer)
		{
			char aPath[128];
			const bool Custom = Source.m_Pack == Imported;
			if(Custom)
			{
				if(!ValidFile(Source.m_aFile))
					return -1;
				str_format(aPath, sizeof(aPath), "ero-audio/%s", Source.m_aFile);
			}
			else
				str_format(aPath, sizeof(aPath), "audio/studio/%s/%d_%d.opus", Dirs[Source.m_Pack], Id, Variant);
			auto File = m_pStorage->OpenFile(aPath, IOFLAG_READ, Custom ? IStorage::TYPE_SAVE : IStorage::TYPE_ALL);
			if(!File)
				return -1;
			const auto Size = io_length(File);
			const bool Ok = Size > 0 && Size <= 65536 && io_read(File, pBuffer, Size) == unsigned(Size);
			io_close(File);
			if(!Ok || !Validate(pBuffer, Size))
				return -1;
			return m_pSound->LoadOpusFromMem(pBuffer, Size, false, aPath);
		}
		void Run() override
		{
			std::vector<unsigned char> vBytes;
			for(int i = 0; i < Count; ++i)
			{
				auto &Source = m_Target.m_aSources[i];
				if(!m_aChanged[i] || !Source.m_Pack)
					continue;
				if(vBytes.empty())
					vBytes.resize(65536);
				auto &Bank = m_aNew[i];
				for(int v = 0; v < Variants(Source.m_Pack); ++v)
				{
					const int Id = Load(Source, i, v, vBytes.data());
					if(Id < 0)
					{
						Bank.Release(m_pSound);
						Source = {};
						m_Failed = i;
						break;
					}
					Bank.m_aSounds[Bank.m_Num++].m_Id = Id;
				}
			}
		}
	};
	struct CRelease final : public IJob
	{
		ISound *m_pSound;
		std::array<CBank, Count> m_aOld{};
		explicit CRelease(ISound *pSound) : m_pSound(pSound) {}
		void Run() override
		{
			for(auto &Bank : m_aOld)
				Bank.Release(m_pSound);
		}
	};
	struct CFolder final : public IJob
	{
		IStorage *m_pStorage;
		char m_aPath[IO_MAX_PATH_LENGTH]{};
		explicit CFolder(IStorage *pStorage) : m_pStorage(pStorage) {}
		void Run() override
		{
			m_pStorage->CreateFolder("ero-audio", IStorage::TYPE_SAVE);
			m_pStorage->GetCompletePath(IStorage::TYPE_SAVE, "ero-audio", m_aPath, sizeof(m_aPath));
		}
	};
	static std::shared_ptr<CFolder> s_pFolder;
	void OpenFolder(CGameClient *pGame)
	{
		if(!s_pFolder)
		{
			s_pFolder = std::make_shared<CFolder>(pGame->Storage());
			pGame->Engine()->AddJob(s_pFolder);
		}
	}
	static std::shared_ptr<CRelease> s_pRelease;
	static std::shared_ptr<CLoad> s_pPending;
	static ISound::CVoiceHandle s_Voice;
	static int s_Next = -1;
	static int64_t s_Due = 0, s_Visible = 0;
	static int s_aVariation[Count]{};

	// The card preview is independent of the active game bank. Never decode on input.
	static std::array<std::array<int, 5>, Imported> s_aCues;
	static bool s_CuesReady = false;
	void InitCues(CGameClient *pGame)
	{
		if(s_CuesReady || !pGame->Sound()->IsSoundEnabled())
			return;
		for(int Pack = 1; Pack < Imported; ++Pack)
		{
			for(int i = 0; i < 5; ++i)
			{
				auto &Sample = s_aCues[Pack][i];
				Sample = -1;
				if(i && !HasKeys(Pack))
					continue;
				char aPath[96];
				str_format(aPath, sizeof(aPath), "audio/studio/%s/%d_%d.opus", Dirs[Pack], i ? Count : SOUND_HOOK_ATTACH_GROUND, i ? i - 1 : 0);
				Sample = pGame->Sound()->LoadOpus(aPath);
			}
		}
		s_CuesReady = true;
	}
	int InterfaceSample(int Fallback)
	{
		const int Pack = Mixes[0].m_Interface;
		if(!s_CuesReady || !HasKeys(Pack))
			return Fallback;
		static unsigned Next = 0;
		const int Sample = s_aCues[Pack][1 + Next++ % 4];
		return Sample < 0 ? Fallback : Sample;
	}
	void Audition(CGameClient *pGame, int Pack)
	{
		StopPreview(pGame);
		if(!Ready || !s_CuesReady || Pack < 0 || Pack >= Imported)
			return;
		const auto &Classic = g_pData->m_aSounds[SOUND_HOOK_ATTACH_GROUND];
		const int Sample = Pack ? s_aCues[Pack][0] : (Classic.m_NumSounds ? Classic.m_aSounds[0].m_Id : -1);
		if(Sample >= 0)
			s_Voice = pGame->Sound()->Play(CSounds::CHN_GLOBAL, Sample, 0, .7f);
	}

	void KeepPreview() { s_Visible = time_get(); }
	bool PlayingSequence() { return s_Next >= 0; }
	void StopPreview(CGameClient *pGame)
	{
		pGame->Sound()->StopVoice(s_Voice);
		s_Voice = {};
		s_Next = -1;
	}
	void Preview(CGameClient *pGame, int Id, bool All)
	{
		StopPreview(pGame);
		if(!Ready || Dirty || Busy || !Supported(Id))
			return;
		const auto *pSet = Set(Id);
		if(!pSet->m_NumSounds)
			return;
		int &Index = s_aVariation[Id];
		Index %= pSet->m_NumSounds;
		const int Sample = pSet->m_aSounds[Index++].m_Id;
		if(Sample >= 0)
			s_Voice = pGame->Sound()->Play(CSounds::CHN_GLOBAL, Sample, 0, .7f);
		if(All)
		{
			int Next = Id + 1;
			while(Next < Count && !Supported(Next))
				++Next;
			s_Next = Next == Count ? -1 : Next;
			const float Duration = Sample < 0 ? 0.f : pGame->Sound()->GetSampleTotalTime(Sample);
			s_Due = time_get() + int64_t((Duration + .14f) * time_freq());
		}
	}
	static void Tick(CGameClient *pGame)
	{
		Ready = pGame->Sound()->IsSoundEnabled() && g_Config.m_SndEnable;
		if(s_pFolder && s_pFolder->Done())
		{
			if(s_pFolder->m_aPath[0])
				pGame->Client()->ViewFile(s_pFolder->m_aPath);
			s_pFolder.reset();
		}
		if(s_pRelease && s_pRelease->Done())
			s_pRelease.reset();
		if(s_pPending && s_pPending->Done())
		{
			StopPreview(pGame);
			auto &Job = *s_pPending;
			for(int i = 0; i < Count; ++i)
			{
				if(!Job.m_aChanged[i])
					continue;
				auto &Bank = s_aBanks[i];
				if(Bank.m_Num)
				{
					if(!s_pRelease)
						s_pRelease = std::make_shared<CRelease>(pGame->Sound());
					s_pRelease->m_aOld[i] = Bank;
				}
				Bank = Job.m_aNew[i];
				s_aSets[i] = {nullptr, Bank.m_Num, Bank.m_aSounds, -1};
			}
			if(s_pRelease)
				pGame->Engine()->AddJob(s_pRelease);
			s_Loaded = Job.m_Target;
			Failed = Job.m_Failed;
			if(!Dirty)
				Mixes[0] = s_Loaded;
			s_pPending.reset();
			Busy = false;
		}
		if(Dirty && !Busy && Ready && !s_pRelease)
		{
			StopPreview(pGame);
			s_pPending = std::make_shared<CLoad>(pGame);
			pGame->Engine()->AddJob(s_pPending);
			Busy = true;
			Dirty = false;
		}
		if(PlayingSequence())
		{
			if(!pGame->m_Menus.IsActive() || time_get() - s_Visible > time_freq() / 5 || !Ready)
				StopPreview(pGame);
			else if(time_get() >= s_Due)
				Preview(pGame, s_Next, true);
		}
	}
	void Shutdown(CGameClient *pGame)
	{
		StopPreview(pGame);
		if(s_CuesReady)
		{
			for(int Pack = 1; Pack < Imported; ++Pack)
				for(int Sample : s_aCues[Pack])
					if(Sample >= 0)
						pGame->Sound()->UnloadSample(Sample);
			s_CuesReady = false;
		}
		if(s_pPending && s_pPending->Done())
			for(auto &Bank : s_pPending->m_aNew)
				Bank.Release(pGame->Sound());
		s_pPending.reset();
		for(auto &Bank : s_aBanks)
			Bank.Release(pGame->Sound());
	}
}

CSoundLoading::CSoundLoading(CGameClient *pGameClient, bool Render) :
	m_pGameClient(pGameClient),
	m_Render(Render)
{
	Abortable(true);
}

void CSoundLoading::Run()
{
	for(int s = 0; s < g_pData->m_NumSounds; s++)
	{
		const char *pLoadingCaption = Localize("Preparing game resources");
		const char *pLoadingContent = Localize("Loading sound files");

		for(int i = 0; i < g_pData->m_aSounds[s].m_NumSounds; i++)
		{
			if(State() == IJob::STATE_ABORTED)
				return;

			int Id = s == SOUND_MENU ? m_pGameClient->Sound()->LoadOpus("audio/ero_sakura.opus") : -1;
			if(Id < 0)
				Id = m_pGameClient->Sound()->LoadWV(g_pData->m_aSounds[s].m_aSounds[i].m_pFilename);
			g_pData->m_aSounds[s].m_aSounds[i].m_Id = Id;
			// try to render a frame
			if(m_Render)
				m_pGameClient->m_Menus.RenderLoading(pLoadingCaption, pLoadingContent, 0);
		}

		if(m_Render)
			m_pGameClient->m_Menus.RenderLoading(pLoadingCaption, pLoadingContent, 1);
	}
}

void CSounds::UpdateChannels()
{
	const float EroVolume = EroExperience::Quiet || g_Config.m_EroUiMute ? 0.f : g_Config.m_EroUiVolume / 100.f;
	if(EroVolume != m_EroVolume)
	{
		m_EroVolume = EroVolume;
		Sound()->SetChannel(CHN_ERO, EroVolume, 0.f);
	}

	const float NewGuiSoundVolume = g_Config.m_SndChatVolume / 100.0f;
	if(NewGuiSoundVolume != m_GuiSoundVolume)
	{
		m_GuiSoundVolume = NewGuiSoundVolume;
		Sound()->SetChannel(CSounds::CHN_GUI, m_GuiSoundVolume, 0.0f);
	}

	const float NewGameSoundVolume = g_Config.m_SndGameVolume / 100.0f;
	if(NewGameSoundVolume != m_GameSoundVolume)
	{
		m_GameSoundVolume = NewGameSoundVolume;
		Sound()->SetChannel(CSounds::CHN_WORLD, 0.9f * m_GameSoundVolume, 1.0f);
		Sound()->SetChannel(CSounds::CHN_GLOBAL, m_GameSoundVolume, 0.0f);
	}

	const float NewMapSoundVolume = g_Config.m_SndMapVolume / 100.0f;
	if(NewMapSoundVolume != m_MapSoundVolume)
	{
		m_MapSoundVolume = NewMapSoundVolume;
		Sound()->SetChannel(CSounds::CHN_MAPSOUND, m_MapSoundVolume, 1.0f);
	}

	float NewBackgroundMusicVolume = g_Config.m_SndBackgroundMusicVolume / 100.0f;
	if(Client()->State() != IClient::STATE_OFFLINE)
	{
		NewBackgroundMusicVolume = std::max(0.f, m_BackgroundMusicVolume - NewBackgroundMusicVolume * Client()->RenderFrameTime() / .45f);
		if(NewBackgroundMusicVolume == 0 && m_BackgroundMusicVolume > 0)
			Stop(SOUND_MENU);
	}
	if(NewBackgroundMusicVolume != m_BackgroundMusicVolume)
	{
		m_BackgroundMusicVolume = NewBackgroundMusicVolume;
		Sound()->SetChannel(CSounds::CHN_MUSIC, m_BackgroundMusicVolume, 1.0f);
	}
}

int CSounds::GetSampleId(int SetId)
{
	if(!g_Config.m_SndEnable || !Sound()->IsSoundEnabled() || m_WaitForSoundJob || SetId < 0 || SetId >= g_pData->m_NumSounds)
		return -1;

	CDataSoundset *pSet = EroAudio::Set(SetId);
	if(!pSet->m_NumSounds)
		return -1;

	if(pSet->m_NumSounds == 1)
		return pSet->m_aSounds[0].m_Id;

	// return random one
	int Id;
	do
	{
		Id = rand() % pSet->m_NumSounds;
	} while(Id == pSet->m_Last);
	pSet->m_Last = Id;
	return pSet->m_aSounds[Id].m_Id;
}

void CSounds::OnInit()
{
	UpdateChannels();
	ClearQueue();

	// load sounds
	if(g_Config.m_ClThreadsoundloading)
	{
		m_pSoundJob = std::make_shared<CSoundLoading>(GameClient(), false);
		GameClient()->Engine()->AddJob(m_pSoundJob);
		m_WaitForSoundJob = true;
		GameClient()->m_Menus.RenderLoading(Localize("Preparing game resources"), Localize("Loading sound files"), 0);
	}
	else
	{
		CSoundLoading(GameClient(), true).Run();
		m_WaitForSoundJob = false;
	}
}

void CSounds::OnReset()
{
	if(Client()->State() >= IClient::STATE_ONLINE)
	{
		EroAudio::StopPreview(GameClient());
		Sound()->StopAll();
		ClearQueue();
	}
}

void CSounds::OnStateChange(int NewState, int OldState)
{
	if(NewState == IClient::STATE_ONLINE || NewState == IClient::STATE_DEMOPLAYBACK)
		OnReset();
}

void CSounds::OnRender()
{
	// check for sound initialisation
	if(m_WaitForSoundJob)
	{
		if(m_pSoundJob->State() == IJob::STATE_DONE)
			m_WaitForSoundJob = false;
		else
			return;
	}

	EroAudio::Tick(GameClient());
	Sound()->SetListenerPosition(GameClient()->m_Camera.m_Center);
	UpdateChannels();

	// play sound from queue
	if(m_QueuePos > 0)
	{
		int64_t Now = time();
		if(m_QueueWaitTime <= Now)
		{
			if(m_aQueue[0].m_Channel != CHN_MUSIC || Client()->State() == IClient::STATE_OFFLINE)
				Play(m_aQueue[0].m_Channel, m_aQueue[0].m_SetId, 1.0f);
			m_QueueWaitTime = Now + time_freq() * 3 / 10; // wait 300ms before playing the next one
			if(--m_QueuePos > 0)
				mem_move(m_aQueue, m_aQueue + 1, m_QueuePos * sizeof(CQueueEntry));
		}
	}
}

void CSounds::ClearQueue()
{
	mem_zero(m_aQueue, sizeof(m_aQueue));
	m_QueuePos = 0;
	m_QueueWaitTime = time();
}

void CSounds::Enqueue(int Channel, int SetId)
{
	if(GameClient()->m_SuppressEvents)
		return;
	if(m_QueuePos >= QUEUE_SIZE)
		return;
	if(Channel != CHN_MUSIC && g_Config.m_ClEditor)
		return;

	m_aQueue[m_QueuePos].m_Channel = Channel;
	m_aQueue[m_QueuePos++].m_SetId = SetId;
}

void CSounds::PlayAndRecord(int Channel, int SetId, float Volume, vec2 Position)
{
	// TODO: Volume and position are currently not recorded for sounds played with this function
	// TODO: This also causes desync sounds during demo playback of demos recorded on high ping servers:
	//       https://github.com/ddnet/ddnet/issues/1282
	CNetMsg_Sv_SoundGlobal Msg;
	Msg.m_SoundId = SetId;
	Client()->SendPackMsgActive(&Msg, MSGFLAG_NOSEND | MSGFLAG_RECORD);

	PlayAt(Channel, SetId, Volume, Position, true);
}

void CSounds::Play(int Channel, int SetId, float Volume)
{
	PlaySample(Channel, GetSampleId(SetId), 0, Volume);
}

void CSounds::PlayAt(int Channel, int SetId, float Volume, vec2 Position, bool LocalAction)
{
	const int Flags = Channel == CHN_WORLD ? ISound::FLAG_WORLD | (LocalAction ? ISound::FLAG_LOCAL_ACTION : 0) : 0;
	PlaySampleAt(Channel, GetSampleId(SetId), Flags, Volume, Position);
}

void CSounds::Stop(int SetId)
{
	if(m_WaitForSoundJob || SetId < 0 || SetId >= g_pData->m_NumSounds)
		return;

	const CDataSoundset *pSet = EroAudio::Set(SetId);
	for(int i = 0; i < pSet->m_NumSounds; i++)
		if(pSet->m_aSounds[i].m_Id != -1)
			Sound()->Stop(pSet->m_aSounds[i].m_Id);
}

bool CSounds::IsPlaying(int SetId)
{
	if(m_WaitForSoundJob || SetId < 0 || SetId >= g_pData->m_NumSounds)
		return false;

	const CDataSoundset *pSet = EroAudio::Set(SetId);
	for(int i = 0; i < pSet->m_NumSounds; i++)
		if(pSet->m_aSounds[i].m_Id != -1 && Sound()->IsPlaying(pSet->m_aSounds[i].m_Id))
			return true;
	return false;
}

ISound::CVoiceHandle CSounds::PlaySample(int Channel, int SampleId, int Flags, float Volume)
{
	if(GameClient()->m_SuppressEvents || (Channel == CHN_MUSIC && !g_Config.m_SndMusic) || SampleId == -1)
		return ISound::CVoiceHandle();

	if(Channel == CHN_MUSIC)
		Flags |= ISound::FLAG_LOOP;

	return Sound()->Play(Channel, SampleId, Flags, Volume);
}

ISound::CVoiceHandle CSounds::PlaySampleAt(int Channel, int SampleId, int Flags, float Volume, vec2 Position)
{
	if(GameClient()->m_SuppressEvents || (Channel == CHN_MUSIC && !g_Config.m_SndMusic) || SampleId == -1)
		return ISound::CVoiceHandle();

	if(Channel == CHN_MUSIC)
		Flags |= ISound::FLAG_LOOP;

	return Sound()->PlayAt(Channel, SampleId, Flags, Volume, Position);
}
