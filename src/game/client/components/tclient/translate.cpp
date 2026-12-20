#include "translate.h"

#include <base/time.h>
#include <engine/http.h>
#include <engine/shared/jsonwriter.h>
#include <game/client/gameclient.h>
#include <game/localization.h>

#include <algorithm>

bool ValidTranslationEndpoint(const char *pUrl)
{
#if defined(CONF_PLATFORM_EMSCRIPTEN)
	return false;
#else
	return Translation::ValidEndpoint(pUrl);
#endif
}

// LibreTranslate API: https://docs.libretranslate.com/api/operations/translate/
class CTranslateBackendLibretranslate final : public ITranslateBackend
{
	std::shared_ptr<IHttpRequest> m_pRequest;

public:
	CTranslateBackendLibretranslate(IHttp &Http, const char *pEndpoint, const char *pText, const char *pTarget)
	{
		CJsonStringWriter Json;
		Json.BeginObject();
		Json.WriteAttribute("q");
		Json.WriteStrValue(pText);
		Json.WriteAttribute("source");
		Json.WriteStrValue("auto");
		Json.WriteAttribute("target");
		Json.WriteStrValue(pTarget);
		Json.WriteAttribute("format");
		Json.WriteStrValue("text");
		Json.EndObject();
		auto pPost = HttpPostJson(pEndpoint, Json.GetOutputString().c_str());
		pPost->PrivatePost();
		pPost->MaxResponseSize(4096);
		pPost->Timeout(CTimeout{3000, 7000, 0, 0});
		m_pRequest = std::move(pPost);
		Http.Run(m_pRequest);
	}

	~CTranslateBackendLibretranslate() override { m_pRequest->Abort(); }

	std::optional<bool> Update(CTranslateResponse &Out) override
	{
		const auto State = m_pRequest->State();
		if(State == EHttpState::QUEUED || State == EHttpState::RUNNING)
			return std::nullopt;
		if(State != EHttpState::DONE || m_pRequest->StatusCode() != 200)
			return false;
		unsigned char *pData;
		size_t Size;
		m_pRequest->Result(&pData, &Size);
		return Translation::Parse(reinterpret_cast<const char *>(pData), Size, Out);
	}
};

const std::vector<STranslateLanguage> g_vTranslateLanguages = {
	{"Arabic", "ar"},
	{"Chinese (Simplified)", "zh"},
	{"Czech", "cs"},
	{"Dutch", "nl"},
	{"English", "en"},
	{"Finnish", "fi"},
	{"French", "fr"},
	{"German", "de"},
	{"Greek", "el"},
	{"Hebrew", "he"},
	{"Hindi", "hi"},
	{"Hungarian", "hu"},
	{"Indonesian", "id"},
	{"Italian", "it"},
	{"Japanese", "ja"},
	{"Korean", "ko"},
	{"Polish", "pl"},
	{"Portuguese", "pt"},
	{"Russian", "ru"},
	{"Spanish", "es"},
	{"Swedish", "sv"},
	{"Turkish", "tr"},
	{"Ukrainian", "uk"},
	{"Vietnamese", "vi"},
};

int TranslateLanguageIndex(const std::vector<STranslateLanguage> &vLanguages, const char *pCode)
{
	for(size_t i = 0; i < vLanguages.size(); i++)
		if(str_comp_nocase(pCode, vLanguages[i].m_pCode) == 0)
			return (int)i;
	for(size_t i = 0; i < vLanguages.size(); i++)
		if(str_comp_nocase("en", vLanguages[i].m_pCode) == 0)
			return (int)i;
	return 0;
}

void CTranslate::ConTranslate(IConsole::IResult *pResult, void *pUserData)
{
	const char *pName;
	if(pResult->NumArguments() == 0)
		pName = nullptr;
	else
		pName = pResult->GetString(0);

	CTranslate *pThis = static_cast<CTranslate *>(pUserData);
	pThis->Translate(pName);
}

void CTranslate::ConTranslateId(IConsole::IResult *pResult, void *pUserData)
{
	CTranslate *pThis = static_cast<CTranslate *>(pUserData);
	pThis->Translate(pResult->GetInteger(0));
}

void CTranslate::OnConsoleInit()
{
	Console()->Register("translate", "?r[name]", CFGFLAG_CLIENT, ConTranslate, this, "Translate last message (of a given name)");
	Console()->Register("translate_id", "v[id]", CFGFLAG_CLIENT, ConTranslateId, this, "Translate last message of the person with this id");
}

static int64_t TranslationTime()
{
	return time_get_nanoseconds().count() / 1000000;
}

bool CTranslate::Enabled() const
{
	return m_aApprovedEndpoint[0] && str_comp(m_aApprovedEndpoint, g_Config.m_TcTranslateEndpoint) == 0;
}

void CTranslate::Enable()
{
	if(!ValidTranslationEndpoint(g_Config.m_TcTranslateEndpoint))
		return;
	Disable();
	// Old configurations may have automatic translation turned on by default.
	g_Config.m_TcTranslateAuto = 0;
	g_Config.m_TcTranslateOutgoing = 0;
	for(char *pCode : {g_Config.m_TcTranslateTarget, g_Config.m_TcTranslateOutgoingTarget})
	{
		const int Index = TranslateLanguageIndex(g_vTranslateLanguages, pCode);
		str_copy(pCode, g_vTranslateLanguages[Index].m_pCode, sizeof(g_Config.m_TcTranslateTarget));
	}
	str_copy(m_aApprovedEndpoint, g_Config.m_TcTranslateEndpoint);
	m_vJobs.reserve(Translation::MAX_JOBS);
}

void CTranslate::ClearSession()
{
	m_vJobs.clear();
	m_Draft = {};
	m_Cache = {};
	m_NextRequest = 0;
}

void CTranslate::Disable()
{
	if(!m_aApprovedEndpoint[0])
		return;
	m_aApprovedEndpoint[0] = 0;
	ClearSession();
	auto &Chat = GameClient()->m_Chat;
	for(auto &Line : Chat.m_aLines)
		Line.m_pTranslateResponse.reset();
	Chat.RebuildChat();
}

void CTranslate::OnStateChange(int NewState, int OldState)
{
	if(m_aApprovedEndpoint[0] && NewState != IClient::STATE_ONLINE)
	{
		for(const auto &Job : m_vJobs)
			if(Job.m_pLine && Job.m_pLine->m_pTranslateResponse == Job.m_pResponse)
				Job.m_pLine->m_pTranslateResponse.reset();
		ClearSession();
	}
}

bool CTranslate::Eligible(const CChat::CLine &Line) const
{
	return Line.m_Initialized && Translation::PublicLine(Line.m_ClientId, Line.m_TeamNumber,
		GameClient()->m_aLocalIds[0], GameClient()->m_aLocalIds[1]) && Translation::IsMessage(Line.m_aText);
}

void CTranslate::Translate(int Id)
{
	if(Id < 0 || Id >= MAX_CLIENTS || !GameClient()->m_aClients[Id].m_Active)
		return;
	Translate(GameClient()->m_aClients[Id].m_aName);
}

void CTranslate::Translate(const char *pName)
{
	auto &Chat = GameClient()->m_Chat;
	if(!Enabled())
	{
		Chat.Echo(Localize("Enable translation in Ero Chat+ first."));
		return;
	}
	if(Client()->State() != IClient::STATE_ONLINE)
		return;
	for(int i = 0; i < CChat::MAX_LINES; ++i)
	{
		auto &Line = Chat.m_aLines[(Chat.m_CurrentLine - i + CChat::MAX_LINES) % CChat::MAX_LINES];
		if(!Eligible(Line) || (pName && str_comp_nocase(Line.m_aName, pName) != 0))
			continue;
		TranslateLine(Line);
		return;
	}
	Chat.Echo(Localize("No public player message to translate."));
}

void CTranslate::TranslateLine(CChat::CLine &Line)
{
	if(!Enabled())
		GameClient()->m_Chat.Echo(Localize("Enable translation in Ero Chat+ first."));
	else if(!Eligible(Line))
		GameClient()->m_Chat.Echo(Localize("No public player message to translate."));
	else if(!Translation::HasRoom(m_vJobs.size(), false))
		GameClient()->m_Chat.Echo(Localize("Translation queue full. Try again shortly."));
	else if(Client()->State() == IClient::STATE_ONLINE)
		Enqueue(&Line, Line.m_aText, g_Config.m_TcTranslateTarget, false);
}

void CTranslate::AutoTranslate(CChat::CLine &Line)
{
	if(Enabled() && g_Config.m_TcTranslateAuto && Client()->State() == IClient::STATE_ONLINE &&
		Translation::HasRoom(m_vJobs.size(), false) && Eligible(Line))
		Enqueue(&Line, Line.m_aText, g_Config.m_TcTranslateTarget, true);
}

void CTranslate::Enqueue(CChat::CLine *pLine, const char *pText, const char *pTarget, bool Automatic)
{
	auto &Job = m_vJobs.emplace_back();
	Job.m_pLine = pLine;
	Job.m_pResponse = std::make_shared<CTranslateResponse>();
	Job.m_Automatic = Automatic;
	Job.m_Deadline = TranslationTime() + Translation::DEADLINE_MS;
	str_copy(Job.m_aText, pText);
	str_copy(Job.m_aTarget, pTarget);
	if(pLine)
	{
		pLine->m_pTranslateResponse = Job.m_pResponse;
		if(!Automatic)
		{
			str_copy(Job.m_pResponse->m_Text, Localize("Translating…"));
			pLine->m_Time = time();
			GameClient()->m_Chat.RebuildChat();
		}
	}
	else
	{
		m_Draft.m_pResponse = Job.m_pResponse;
		std::rotate(m_vJobs.begin(), m_vJobs.end() - 1, m_vJobs.end());
	}
}

bool CTranslate::MatchesDraft() const
{
	const auto &Chat = GameClient()->m_Chat;
	return m_Draft.m_pResponse && Enabled() && g_Config.m_TcTranslateOutgoing &&
		Client()->State() == IClient::STATE_ONLINE && Chat.m_Mode == m_Draft.m_Channel &&
		g_Config.m_ClDummy == m_Draft.m_Connection &&
		str_comp(m_Draft.m_aTarget, g_Config.m_TcTranslateOutgoingTarget) == 0 &&
		str_comp(m_Draft.m_aOriginal, Chat.m_Input.GetString()) == 0;
}

bool CTranslate::CancelDraft()
{
	if(!m_Draft.m_pResponse)
		return false;
	std::erase_if(m_vJobs, [](const CTranslateJob &Job) { return !Job.m_pLine; });
	m_Draft = {};
	return true;
}

CTranslate::ESubmit CTranslate::HandleEnter(bool Confirm)
{
	auto &Chat = GameClient()->m_Chat;
	const char *pText = Chat.m_Input.GetString();
	if(!Enabled() || !g_Config.m_TcTranslateOutgoing || !*pText || *str_utf8_skip_whitespaces(pText) == '/')
		return ESubmit::PASS;
	if(MatchesDraft())
	{
		const auto &Result = *m_Draft.m_pResponse;
		if(!Result.m_Error)
		{
			if(!Translation::CanPost(Confirm, m_Draft.m_Seen, Result.m_Error, Result.m_Text, MAX_CHAT_LENGTH))
				return ESubmit::KEEP;
			if(Chat.m_PendingChatCounter >= 3)
			{
				Chat.Echo(Localize("Chat queue full. Try confirming again shortly."));
				return ESubmit::KEEP;
			}
			// Only this explicit confirmation can post a translation. Never execute it as a bind.
			Chat.SendChatQueued(Result.m_Text);
			CancelDraft();
			return ESubmit::SENT;
		}
	}
	CancelDraft();
	if(Client()->State() != IClient::STATE_ONLINE || !Translation::IsMessage(pText) || !Translation::HasRoom(m_vJobs.size(), true))
	{
		Chat.Echo(Localize("Cannot translate this draft. Nothing sent."));
		return ESubmit::KEEP;
	}
	str_copy(m_Draft.m_aOriginal, pText);
	str_copy(m_Draft.m_aTarget, g_Config.m_TcTranslateOutgoingTarget);
	m_Draft.m_Channel = Chat.m_Mode;
	m_Draft.m_Connection = g_Config.m_ClDummy;
	Enqueue(nullptr, pText, m_Draft.m_aTarget, false);
	return ESubmit::KEEP;
}

const char *CTranslate::DraftStatus(char *pBuffer, int Size)
{
	if(!MatchesDraft())
		return nullptr;
	const auto &Result = *m_Draft.m_pResponse;
	if(Result.m_Error)
		return Localize("Translation failed or too long. Enter retries. Esc cancels.");
	if(!Result.m_Text[0])
		return Localize("Translating… Esc cancels.");
	str_format(pBuffer, Size, "%s [%s]\n%s", Localize("Ctrl+Enter to send · Esc to cancel"), m_Draft.m_aTarget, Result.m_Text);
	return pBuffer;
}

void CTranslate::PreviewRendered()
{
	if(MatchesDraft() && !m_Draft.m_pResponse->m_Error && m_Draft.m_pResponse->m_Text[0])
		m_Draft.m_Seen = true;
}

void CTranslate::OnRender()
{
	if(!m_aApprovedEndpoint[0])
		return;
	if(!Enabled())
	{
		Disable();
		return;
	}
	if(m_Draft.m_pResponse && !MatchesDraft())
		CancelDraft();
	if(m_vJobs.empty())
		return;

	const int64_t Now = TranslationTime();
	int Active = 0;
	for(const auto &Job : m_vJobs)
		Active += Job.m_pBackend != nullptr;
	bool Rebuild = false;
	std::erase_if(m_vJobs, [&](CTranslateJob &Job) {
		auto *pLine = Job.m_pLine;
		if(pLine && pLine->m_pTranslateResponse != Job.m_pResponse)
			return true;
		if(pLine && ((Job.m_Automatic && !g_Config.m_TcTranslateAuto) || str_comp(Job.m_aTarget, g_Config.m_TcTranslateTarget) != 0))
		{
			pLine->m_pTranslateResponse.reset();
			Rebuild = true;
			return true;
		}
		auto &Result = *Job.m_pResponse;
		bool Ok = false;
		if(Now < Job.m_Deadline)
		{
			if(!Job.m_pBackend)
			{
				if(const auto *pCached = m_Cache.Find(Job.m_aText, Job.m_aTarget))
				{
					Result = *pCached;
					Ok = true;
				}
				else if(Active >= int(Translation::MAX_ACTIVE) || Now < m_NextRequest)
					return false;
				else if(str_comp_nocase(Job.m_aTarget, g_vTranslateLanguages[TranslateLanguageIndex(g_vTranslateLanguages, Job.m_aTarget)].m_pCode) == 0)
				{
					Job.m_pBackend = std::make_unique<CTranslateBackendLibretranslate>(*Http(), m_aApprovedEndpoint, Job.m_aText, Job.m_aTarget);
					m_NextRequest = Now + 350;
					++Active;
					return false;
				}
			}
			else
			{
				const auto Done = Job.m_pBackend->Update(Result);
				if(!Done.has_value())
					return false;
				Ok = *Done;
				if(Ok)
					m_Cache.Save(Job.m_aText, Job.m_aTarget, Result);
				else
					m_NextRequest = Now + 2000;
			}
		}
		if(!Ok || (!pLine && str_length(Result.m_Text) >= MAX_CHAT_LENGTH))
		{
			Result.m_Error = true;
			str_copy(Result.m_Text, Localize("Translation unavailable. Check the server and language."));
		}
		if(pLine)
		{
			if(!Job.m_Automatic)
				pLine->m_Time = time();
			Rebuild = true;
		}
		return true;
	});
	if(Rebuild)
		GameClient()->m_Chat.RebuildChat();
}
