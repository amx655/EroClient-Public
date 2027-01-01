#include <base/log.h>
#include <curl/curl.h>
#include <base/hash.h>
#include <engine/shared/json.h>
#include <set>
namespace EroFinish
{
	static std::string ProfileName(CURL *Curl, std::string Link)
	{
		auto First = Link.find_first_not_of(" \t");
		if(First == Link.npos || Link.find_first_of("\r\n") != Link.npos)
			return {};
		Link = Link.substr(First, Link.find_last_not_of(" \t") - First + 1);
		if(Link.find("://") == Link.npos)
			return Link.size() < 64 && str_utf8_check(Link.c_str()) ? Link : std::string{};
		if(Link.starts_with("https://www.kog.tw/"))
			Link.erase(8, 4);
		std::string Value;
		for(auto Prefix : {"https://kog.tw/#p=players&player=", "https://kog.tw/#p=player&player=", "https://kog.tw/#p=ranks&player=", "https://kog.tw/players/", "https://kog.tw/player/"})
			if(Link.starts_with(Prefix))
			{
				Value = Link.substr(str_length(Prefix));
				break;
			}
		if(Value.empty() || Value.size() > 180)
			return {};
		Value = Value.substr(0, Value.find_first_of("&#?"));
		std::replace(Value.begin(), Value.end(), '+', ' ');
		int Len = 0;
		char *Data = curl_easy_unescape(Curl, Value.c_str(), int(Value.size()), &Len);
		if(!Data)
			return {};
		std::string Name(Data, Len);
		curl_free(Data);
		if(Len <= 0 || Len >= 64 || !str_utf8_check(Name.c_str()) || Name.find_first_of("\r\n") != Name.npos || int(str_length(Name.c_str())) != Len)
			return {};
		return Name;
	}
	static size_t WriteResponse(char *Data, size_t Size, size_t Count, void *User)
	{
		auto &Out = *static_cast<std::string *>(User);
		if(Size * Count > 4 * 1024 * 1024 - Out.size())
			return 0;
		Out.append(Data, Size * Count);
		return Size * Count;
	}
	static int Progress(void *Data, curl_off_t Total, curl_off_t Bytes, curl_off_t, curl_off_t)
	{
		auto &J = *static_cast<CSync *>(Data);
		if(Total > 0 && J.m_Progress >= 20 && J.m_Progress < 80)
			J.m_Progress = 20 + int(60.0 * Bytes / Total);
		return J.m_Stop ? 1 : 0;
	}
	using Json = std::unique_ptr<json_value, decltype(&json_value_free)>;
	static std::string Field(const json_value &V, const char *Key)
	{
		const auto &F = V[Key];
		return F.type == json_string && F.u.string.length == unsigned(str_length((const char *)F)) ? (const char *)F : "";
	}
	static bool Parse(CSync &J, const std::string &Name, const std::string &Body)
	{
		Json Envelope(JsonParse(Body.data(), Body.size()), json_value_free);
		if(!Envelope || (*Envelope)["status"].type != json_integer || (*Envelope)["status"].u.integer != 200)
			return false;
		auto Data = Field(*Envelope, "data");
		Json Root(JsonParse(Data.data(), Data.size()), json_value_free);
		if(!Root || Field((*Root)["points"], "Name") != Name)
			return false;
		const auto &Rows = (*Root)["mapsFinished"];
		if(Rows.type != json_array || Rows.u.array.length > 5000)
			return false;
		std::set<std::string> Seen;
		const auto &Tee = (*Root)["last_tee"];
		std::string Skin = Tee.type == json_array && Tee.u.array.length ? Field(Tee[0], "SkinName") : "";
		if(Skin.size() >= 64 || !str_utf8_check(Skin.c_str()) || !str_valid_filename(Skin.c_str()))
			Skin.clear();
		auto SkinColor = [&](const char *Key) {
			if(Tee.type != json_array || !Tee.u.array.length)
				return -1;
			const auto &Value = Tee[0][Key];
			return Value.type == json_integer && Value.u.integer >= 0 && Value.u.integer <= 0xffffff ? int(Value.u.integer) : -1;
		};
		const int BodyColor = SkinColor("SkinColorBody"), FeetColor = SkinColor("SkinColorFeet");
		for(unsigned i = 0; i < Rows.u.array.length; i++)
		{
			if(J.m_Stop)
				return false;
			J.m_Progress = 80 + 19 * i / Rows.u.array.length;
			const auto &Row = Rows[int(i)];
			auto Map = Field(Row, "Map"), Date = Field(Row, "TS");
			const auto &T = Row["T"];
			double Seconds = T.type == json_double ? T.u.dbl : T.type == json_integer ? double(T.u.integer) :
												    0;
			if(!(Seconds >= .001 && Seconds < 2000000) || Map.empty() || Map.size() >= 128 || !str_utf8_check(Map.c_str()) || Map.find_first_of("\r\n") != Map.npos || Row["count"].type != json_integer || Row["count"].u.integer < 1)
				return false;
			CResult R;
			str_copy(R.m_Skin, Skin.c_str());
			R.m_Body = BodyColor;
			R.m_Feet = FeetColor;
			R.m_Time = int(std::round(Seconds * 1000));
			str_copy(R.m_Map, Map.c_str());
			str_copy(R.m_Name, Name.c_str());
			if(Date.size() == 19 && Date.find_first_not_of("0123456789 :-") == Date.npos)
				R.m_Date = Date;
			std::string Key = Name + "\n" + Map + "\n" + std::to_string(R.m_Time);
			char Hash[65];
			sha256_str(sha256(Key.data(), Key.size()), Hash, sizeof(Hash));
			R.m_Id = "kog-" + std::string(Hash);
			if(!Seen.insert(R.m_Id).second || J.m_S->FileExists(("finish-cards/" + R.m_Id + ".png").c_str(), IStorage::TYPE_SAVE))
			{
				J.m_Skipped++;
				continue;
			}
			J.m_Items.push_back(std::move(R));
		}
		return true;
	}
	void CSync::Run()
	{
		std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> Curl(curl_easy_init(), curl_easy_cleanup);
		auto H = Curl.get();
		if(!H)
		{
			log_error("finish-sync", "curl init failed");
			return;
		}
		const auto Name = ProfileName(H, m_Link);
		if(Name.empty())
		{
			m_Error = "Invalid KoG profile";
			return;
		}
		std::string Body;
		curl_slist *Headers = curl_slist_append(nullptr, "X-Requested-With: XMLHttpRequest");
		Headers = curl_slist_append(Headers, "Content-Type: application/json;charset=UTF-8");
		std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> Guard(Headers, curl_slist_free_all);
		curl_easy_setopt(H, CURLOPT_USERAGENT, "EroClient/11.6.0");
		curl_easy_setopt(H, CURLOPT_SSL_VERIFYPEER, 1L);
		curl_easy_setopt(H, CURLOPT_SSL_VERIFYHOST, 2L);
		curl_easy_setopt(H, CURLOPT_HTTPHEADER, Headers);
		curl_easy_setopt(H, CURLOPT_COOKIEFILE, "");
		curl_easy_setopt(H, CURLOPT_REFERER, "https://kog.tw/");
		curl_easy_setopt(H, CURLOPT_TIMEOUT, 20L);
		curl_easy_setopt(H, CURLOPT_CONNECTTIMEOUT, 12L);
		curl_easy_setopt(H, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(H, CURLOPT_WRITEFUNCTION, WriteResponse);
		curl_easy_setopt(H, CURLOPT_WRITEDATA, &Body);
		curl_easy_setopt(H, CURLOPT_XFERINFOFUNCTION, Progress);
		curl_easy_setopt(H, CURLOPT_XFERINFODATA, this);
		curl_easy_setopt(H, CURLOPT_NOPROGRESS, 0L);
		bool SessionCookie = false;
		auto Request = [&](const char *Stage, const char *Url) {
			if(m_Stop)
				return false;
			Body.clear();
			long Http = 0, Verify = 0;
			auto Code = curl_easy_setopt(H, CURLOPT_URL, Url);
			if(Code == CURLE_OK)
				Code = curl_easy_perform(H);
			curl_easy_getinfo(H, CURLINFO_RESPONSE_CODE, &Http);
			curl_easy_getinfo(H, CURLINFO_SSL_VERIFYRESULT, &Verify);
			curl_slist *Cookies = nullptr;
			const auto CookieCode = curl_easy_getinfo(H, CURLINFO_COOKIELIST, &Cookies);
			SessionCookie = Cookies != nullptr;
			curl_slist_free_all(Cookies);
			// Never log headers, URLs, response text, profile names or session values.
			log_info("finish-sync", "%s HTTP=%ld CURL=%d (%s) TLS_verify=%ld cookie=%d cookie_info=%d",
				Stage, Http, int(Code), curl_easy_strerror(Code), Verify, int(SessionCookie), int(CookieCode));
			if(Code != CURLE_OK || Http != 200)
			{
				m_Error = (Code == CURLE_PEER_FAILED_VERIFICATION || Code == CURLE_SSL_CONNECT_ERROR || Code == CURLE_SSL_CACERT_BADFILE) ? "KoG TLS" : Stage;
				m_Detail = " HTTP " + std::to_string(Http) + " / CURL " + std::to_string(int(Code));
				return false;
			}
			return true;
		};
		// KoG establishes the session cookie on its home page.
		if(!Request("KoG session", "https://kog.tw/"))
			return;
		m_Progress = 5;
		if(!Request("KoG nonce", "https://kog.tw/api.php?type=csrf-token"))
			return;
		Json Token(JsonParse(Body.data(), Body.size()), json_value_free);
		auto Nonce = Token ? Field(*Token, "nonce") : std::string{};
		if(Nonce.empty() || Nonce.size() > 128)
		{
			m_Error = "Invalid KoG nonce";
			log_error("finish-sync", "nonce absent or invalid");
			return;
		}
		if(!SessionCookie)
		{
			m_Error = "Missing KoG session cookie";
			log_error("finish-sync", "session cookie absent after nonce");
			return;
		}
		char A[1024], B[512];
		std::string Payload = std::string("{\"type\":\"players\",\"nonce\":\"") + EscapeJson(A, sizeof(A), Nonce.c_str()) + "\",\"player\":\"" + EscapeJson(B, sizeof(B), Name.c_str()) + "\",\"tz\":\"UTC\"}";
		if(curl_easy_setopt(H, CURLOPT_POSTFIELDS, Payload.c_str()) != CURLE_OK)
		{
			m_Error = "KoG POST";
			return;
		}
		m_Progress = 20;
		if(!Request("KoG POST", "https://kog.tw/api.php"))
			return;
		if(!Parse(*this, Name, Body))
		{
			m_Error = "Unexpected KoG profile data";
			log_error("finish-sync", "profile parse failed");
			return;
		}
		if(m_Stop)
			return;
		if(!m_Catalog)
			m_Catalog = ReadCatalog(m_S);
		if(!m_Catalog || !m_Catalog->Fresh())
		{
			curl_easy_setopt(H, CURLOPT_HTTPGET, 1L);
			if(Request("KoG catalog", "https://kog.tw/get.php?p=maps&p=maps") && !m_Stop)
			{
				auto New = ParseCatalog(Body, time_timestamp());
				if(New && (!m_Catalog || New->m_Maps.size() * 10 >= m_Catalog->m_Maps.size() * 9))
				{
					m_Catalog = New;
					CacheCatalog(m_S, Body, New->m_Fetched);
				}
			}
		}
		if(m_Stop)
			return;
		for(auto &R : m_Items)
		{
			if(m_Catalog)
			{
				auto It = m_Catalog->m_Maps.find(R.m_Map);
				if(It != m_Catalog->m_Maps.end())
				{
					R.m_ExportMap = It->second;
					R.m_Category = It->second.m_Category;
					R.m_Stars = It->second.m_Stars;
					continue;
				}
			}
			++m_Missing;
		}
		{
			m_Progress = 100;
			m_Error = "";
		}
	}
}
