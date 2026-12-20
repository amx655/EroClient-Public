#ifndef GAME_CLIENT_COMPONENTS_ERO_PLAYER_SEARCH_H
#define GAME_CLIENT_COMPONENTS_ERO_PLAYER_SEARCH_H

#include <base/str.h>
#include <cstddef>

// A bounded cursor over the unfiltered DDNet browser. The caller restarts it
// when the query, page or browser generation changes. No borrowed pointers.
struct CEroPlayerSearch
{
	static constexpr int LIMIT = 32;
	struct CMatch
	{
		int m_Server;
		size_t m_Player;
	};
	CMatch m_aMatches[LIMIT]{};
	int m_Count = 0;
	int m_Pass = 0;
	int m_Server = 0;
	size_t m_Player = 0;

	template<class TBrowser>
	bool Advance(TBrowser *pBrowser, const char *pQuery, int Page, int Budget = 1024)
	{
		const int Offset = Page * LIMIT;
		while(m_Pass < 2)
		{
			while(m_Server < pBrowser->NumServers())
			{
				if(--Budget < 0)
					return false;
				const auto *pInfo = pBrowser->Get(m_Server);
				if(pInfo && pInfo->m_aAddress[0])
				{
					while(m_Player < pInfo->m_vClients.size())
					{
						if(--Budget < 0)
							return false;
						const size_t Player = m_Player++;
						const char *pName = pInfo->m_vClients[Player].m_aName;
						if((str_utf8_comp_nocase(pName, pQuery) == 0) != (m_Pass == 0))
							continue;
						if(m_Pass && !str_utf8_find_nocase(pName, pQuery))
							continue;
						if(m_Count >= Offset && m_Count < Offset + LIMIT)
							m_aMatches[m_Count - Offset] = {m_Server, Player};
						++m_Count;
					}
				}
				m_Player = 0;
				++m_Server;
			}
			m_Server = 0;
			++m_Pass;
		}
		return true;
	}
};
#endif
