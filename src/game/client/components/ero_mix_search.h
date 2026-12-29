#ifndef GAME_CLIENT_COMPONENTS_ERO_MIX_SEARCH_H
#define GAME_CLIENT_COMPONENTS_ERO_MIX_SEARCH_H
#include <base/str.h>
#include <algorithm>
#include <string>

namespace EroMixSearch
{
	enum EForm { NORMAL, LATIN, SWAPPED };
	inline std::string Form(const char *p, EForm Mode)
	{
		static constexpr const char *apLatin[] = {"a","b","v","g","d","e","zh","z","i","y","k","l","m","n","o","p","r","s","t","u","f","h","ts","ch","sh","sch","","y","","e","yu","ya"};
		static constexpr char aKeys[] = "f,dult;pbqrkvyjghcnea[wxio]sm'.z";
		std::string Result;
		while(*p)
		{
			int C = str_utf8_tolower_codepoint(str_utf8_decode(&p));
			if(C == 0x451)
				C = 0x435;
			const int Index = C - 0x430;
			if(Mode == LATIN && Index >= 0 && Index < 32)
			{
				Result += apLatin[Index];
				continue;
			}
			if(Mode == SWAPPED)
			{
				if(Index >= 0 && Index < 32)
					C = aKeys[Index];
				else if(C > 0 && C < 128)
				{
					auto It = std::find(aKeys, aKeys + 32, C);
					if(It != aKeys + 32)
						C = 0x430 + int(It - aKeys);
				}
			}
			if(C <= 32 || C == '_' || C == '-' || C == '.')
			{
				if(!Result.empty() && Result.back() != ' ')
					Result += ' ';
				continue;
			}
			char aBytes[4];
			const int N = str_utf8_encode(aBytes, C);
			if(N > 0)
				Result.append(aBytes, N);
		}
		if(!Result.empty() && Result.back() == ' ')
			Result.pop_back();
		return Result;
	}

	struct CQuery
	{
		std::string m_Text, m_Latin, m_Swapped;
		explicit CQuery(const char *pText) :
			m_Text(Form(pText, NORMAL)), m_Latin(Form(pText, LATIN)), m_Swapped(Form(pText, SWAPPED)) {}

		int Score(const std::string &Name, const std::string &Tags) const
		{
			if(m_Text.empty() || Name == m_Text)
				return 0;
			if(Name.starts_with(m_Text))
				return 1;
			if(Name.find(m_Text) != std::string::npos)
				return 2;
			const std::string All = Name + " " + Tags;
			if(All.find(m_Text) != std::string::npos)
				return 3;
			if((!m_Swapped.empty() && All.find(m_Swapped) != std::string::npos) ||
				(!m_Latin.empty() && Form(All.c_str(), LATIN).find(m_Latin) != std::string::npos))
				return 4;
			size_t Bytes, Length;
			str_utf8_stats(m_Text.c_str(), m_Text.size() + 1, 128, &Bytes, &Length);
			if(Length >= 3)
			{
				const int Limit = Length >= 6 ? 2 : 1;
				if(str_utf8_dist(Name.c_str(), m_Text.c_str()) <= Limit)
					return 5;
				for(size_t Start = 0; Start < All.size();)
				{
					const size_t End = All.find(' ', Start);
					const auto Word = All.substr(Start, End - Start);
					if(str_utf8_dist(Word.c_str(), m_Text.c_str()) <= Limit)
						return 6;
					if(End == std::string::npos)
						break;
					Start = End + 1;
				}
			}
			return -1;
		}
	};
}
#endif
