#ifndef GAME_CLIENT_COMPONENTS_TCLIENT_TRANSLATION_POLICY_H
#define GAME_CLIENT_COMPONENTS_TCLIENT_TRANSLATION_POLICY_H

#include <base/str.h>
#include <engine/shared/json.h>

#include <array>
#include <memory>
#include <cstring>
#include <cstdint>
#include <string_view>

namespace Translation
{
	constexpr unsigned MAX_JOBS = 8;
	constexpr unsigned MAX_ACTIVE = 2;
	constexpr int64_t DEADLINE_MS = 15000;

	inline bool ValidEndpoint(std::string_view Url)
	{
		if(Url.size() >= 256 || !Url.ends_with("/translate"))
			return false;
		const bool Local = Url.starts_with("http://");
		if(!Local && !Url.starts_with("https://"))
			return false;
		Url.remove_prefix(Local ? 7 : 8);
		if(Url.size() <= 10)
			return false;
		Url.remove_suffix(10);
		const auto Colon = Url.find(':');
		const auto Host = Url.substr(0, Colon);
		if(Host.empty() || Host.front() == '.' || Host.back() == '.' ||
			Host.find("..") != Host.npos || Host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != Host.npos ||
			(Local && Host != "127.0.0.1"))
			return false;
		if(Colon == Url.npos)
			return true;
		const auto Port = Url.substr(Colon + 1);
		if(Port.empty() || Port.size() > 5)
			return false;
		int Number = 0;
		for(char C : Port)
		{
			if(C < '0' || C > '9')
				return false;
			Number = Number * 10 + (C - '0');
		}
		return Number > 0 && Number <= 65535;
	}

	inline bool IsMessage(const char *pText)
	{
		if(!str_utf8_check(pText))
			return false;
		const char *pFirst = str_utf8_skip_whitespaces(pText);
		if(!*pFirst || *pFirst == '/' || *pFirst == '!')
			return false;
		while(*pText)
		{
			const int Code = str_utf8_decode(&pText);
			if(Code < 32 || (Code >= 127 && Code <= 159) || (Code >= 0x2028 && Code <= 0x202e) ||
				(Code >= 0x2066 && Code <= 0x2069))
				return false;
		}
		return true;
	}

	template<class T>
	bool Parse(const char *pData, size_t Size, T &Out)
	{
		if(!pData || !Size || Size > 4096)
			return false;
		std::unique_ptr<json_value, decltype(&json_value_free)> pRoot(JsonParse(pData, Size), json_value_free);
		if(!pRoot || pRoot->type != json_object || json_object_get(pRoot.get(), "error") != &json_value_none)
			return false;
		const auto *pText = json_object_get(pRoot.get(), "translatedText");
		if(pText->type != json_string || pText->u.string.length >= sizeof(Out.m_Text) ||
			std::strlen(pText->u.string.ptr) != pText->u.string.length || !IsMessage(pText->u.string.ptr))
			return false;
		Out = {};
		str_copy(Out.m_Text, pText->u.string.ptr);
		const auto *pLanguage = json_object_get(json_object_get(pRoot.get(), "detectedLanguage"), "language");
		if(pLanguage->type == json_string && pLanguage->u.string.length < sizeof(Out.m_Language) &&
			std::strspn(pLanguage->u.string.ptr, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-") == pLanguage->u.string.length)
			str_copy(Out.m_Language, pLanguage->u.string.ptr);
		return true;
	}

	inline bool CanPost(bool Confirm, bool Seen, bool Error, std::string_view Text, size_t Limit)
	{
		return Confirm && Seen && !Error && !Text.empty() && Text.size() < Limit;
	}

	inline bool PublicLine(int Sender, int Channel, int Local, int Dummy)
	{
		return Sender >= 0 && Channel == 0 && Sender != Local && Sender != Dummy;
	}

	inline bool HasRoom(unsigned Count, bool Draft)
	{
		// Reserve a slot for the user's draft even in a busy chat.
		return Count < MAX_JOBS - (Draft ? 0 : 1);
	}

	template<class T>
	class CCache
	{
		struct CEntry
		{
			std::array<char, 256> m_aText{};
			std::array<char, 16> m_aTarget{};
			T m_Result{};
		};
		std::array<CEntry, 32> m_aEntries{};
		unsigned m_Next = 0;

	public:
		const T *Find(std::string_view Text, std::string_view Target) const
		{
			for(const auto &Entry : m_aEntries)
				if(Entry.m_aText[0] && Target == Entry.m_aTarget.data() && Text == Entry.m_aText.data())
					return &Entry.m_Result;
			return nullptr;
		}

		void Save(std::string_view Text, std::string_view Target, const T &Result)
		{
			if(Text.empty() || Text.size() >= 256 || Target.size() >= 16)
				return;
			auto &Entry = m_aEntries[m_Next++ % m_aEntries.size()];
			Text.copy(Entry.m_aText.data(), Text.size());
			Entry.m_aText[Text.size()] = 0;
			Target.copy(Entry.m_aTarget.data(), Target.size());
			Entry.m_aTarget[Target.size()] = 0;
			Entry.m_Result = Result;
		}
	};
}
#endif
