#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_TRANSLATE_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_TRANSLATE_H

#include "translation_policy.h"

#include <game/client/component.h>
#include <game/client/components/chat.h>

#include <memory>
#include <optional>
#include <vector>

class ITranslateBackend
{
public:
	virtual ~ITranslateBackend() = default;
	virtual std::optional<bool> Update(CTranslateResponse &Out) = 0;
};

struct STranslateLanguage
{
	const char *m_pName;
	const char *m_pCode;
};

extern const std::vector<STranslateLanguage> g_vTranslateLanguages;
int TranslateLanguageIndex(const std::vector<STranslateLanguage> &vLanguages, const char *pCode);
bool ValidTranslationEndpoint(const char *pUrl);

class CTranslate : public CComponent
{
	struct CTranslateJob
	{
		std::unique_ptr<ITranslateBackend> m_pBackend;
		CChat::CLine *m_pLine = nullptr; // null for the pending draft
		std::shared_ptr<CTranslateResponse> m_pResponse;
		char m_aText[MAX_CHAT_LENGTH]{};
		char m_aTarget[16]{};
		int64_t m_Deadline = 0;
		bool m_Automatic = false;
	};
	std::vector<CTranslateJob> m_vJobs;
	Translation::CCache<CTranslateResponse> m_Cache;
	char m_aApprovedEndpoint[256]{};
	int64_t m_NextRequest = 0;

	struct CDraft
	{
		char m_aOriginal[MAX_CHAT_LENGTH]{};
		char m_aTarget[16]{};
		int m_Channel = 0;
		int m_Connection = 0;
		bool m_Seen = false;
		std::shared_ptr<CTranslateResponse> m_pResponse;
	};
	CDraft m_Draft;

	static void ConTranslate(IConsole::IResult *pResult, void *pUserData);
	static void ConTranslateId(IConsole::IResult *pResult, void *pUserData);
	bool Eligible(const CChat::CLine &Line) const;
	bool MatchesDraft() const;
	void ClearSession();
	void Enqueue(CChat::CLine *pLine, const char *pText, const char *pTarget, bool Automatic);

public:
	int Sizeof() const override { return sizeof(*this); }
	void OnConsoleInit() override;
	void OnRender() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnShutdown() override { ClearSession(); }

	bool Enabled() const;
	void Enable();
	void Disable();
	void Translate(int Id);
	void Translate(const char *pName);
	void TranslateLine(CChat::CLine &Line);
	void AutoTranslate(CChat::CLine &Line);
	bool CancelDraft();
	enum class ESubmit { PASS, KEEP, SENT };
	ESubmit HandleEnter(bool Confirm);
	const char *DraftStatus(char *pBuffer, int Size);
	void PreviewRendered();
};

#endif
