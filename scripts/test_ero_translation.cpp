#include <game/client/components/tclient/translation_policy.h>

#include <cassert>
#include <cstdio>
#include <string>

struct CAnswer
{
	char m_Text[1024]{};
	char m_Language[16]{};
};

int main()
{
	using namespace Translation;
	assert(ValidEndpoint("https://translate.example.org/translate"));
	assert(ValidEndpoint("http://127.0.0.1:5000/translate"));
	for(auto *pUrl : {"", "http://translate", "https://translate", "http://example.org/translate",
		    "http://127.0.0.1@somewhere/translate", "https://a:0/translate", "https://a:65536/translate",
		    "https://a/translate?key=x", "https://a/../translate", "https://a#p/translate", "https://user:key@host/translate"})
		assert(!ValidEndpoint(pUrl));

	assert(PublicLine(4, 0, 1, 2));
	for(int Sender : {-2, -1, 1, 2})
		assert(!PublicLine(Sender, 0, 1, 2));
	for(int Team : {1, 2, 3})
		assert(!PublicLine(4, Team, 1, 2));
	assert(!IsMessage("  /login private") && !IsMessage("!bind") && !IsMessage(" \nchat"));
	assert(HasRoom(6, false) && !HasRoom(7, false) && HasRoom(7, true) && !HasRoom(8, true));

	CAnswer Reply;
	auto Read = [&](std::string_view Json) { return Parse(Json.data(), Json.size(), Reply); };
	assert(Read(R"({"translatedText":"Привет","detectedLanguage":{"language":"en","confidence":95}})"));
	assert(!std::strcmp(Reply.m_Text, "Привет") && !std::strcmp(Reply.m_Language, "en"));
	CCache<CAnswer> Cache;
	Cache.Save("Hello", "ru", Reply);
	assert(!Cache.Find("Hello", "fr") && Cache.Find("Hello", "ru"));
	assert(Read(R"({"translatedText":"Hello"})") && !Reply.m_Language[0]);
	assert(!Read("{}") && !Read("invalid") && !Read(R"({"translatedText":1})"));
	assert(!Read(R"({"translatedText":" /kill"})") && !Read(R"({"translatedText":"ok\u0000hidden"})"));
	assert(!Read(R"({"translatedText":"ok\n/command"})") && !Read(R"({"translatedText":"  "})"));
	assert(!Read(R"({"error":"bad","translatedText":"untrusted"})"));
	assert(!Read(std::string(4097, ' ')));
	for(int i = 0; i < 32; ++i)
		Cache.Save(std::to_string(i), "en", Reply);
	assert(!Cache.Find("Hello", "ru") && Cache.Find("31", "en"));
	assert(!CanPost(false, true, false, "hello", 256));
	assert(!CanPost(true, false, false, "hello", 256));
	assert(!CanPost(true, true, true, "hello", 256));
	assert(!CanPost(true, true, false, std::string(256, 'x'), 256));
	assert(CanPost(true, true, false, "hello", 256));
	std::puts("PASS endpoint, message scope, payloads, language, cache, queue and confirmation");
}
