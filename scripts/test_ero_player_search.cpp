// Standalone regression test. Link with base/str.cpp and unicode/tolower{,_data}.cpp.
#include <game/client/components/ero_player_search.h>

#include <array>
#include <cassert>
#include <cstdio>

struct CTestBrowser
{
	struct CPlayer
	{
		char m_aName[32]{};
	};
	struct CServer
	{
		char m_aAddress[16] = "localhost";
		std::array<CPlayer, 32> m_vClients;
	};
	std::array<CServer, 4> m_aServers;
	int NumServers() const { return (int)m_aServers.size(); }
	const CServer *Get(int Index) const { return &m_aServers.at(Index); }
	// Intentionally no selection or filtered view.
};

int main()
{
	CTestBrowser Browser;
	int Id = 0;
	for(auto &Server : Browser.m_aServers)
		for(auto &Player : Server.m_vClients)
			std::snprintf(Player.m_aName, sizeof(Player.m_aName), "Test%d", Id++);
	std::snprintf(Browser.m_aServers[0].m_vClients[0].m_aName, 32, "ИмЯ2");
	for(int i : {1, 3})
		std::snprintf(Browser.m_aServers[i].m_vClients[0].m_aName, 32, "имя");

	auto Search = [&](const char *pQuery, int Page) {
		CEroPlayerSearch Results;
		for(int i = 0; i < 500; ++i)
			if(Results.Advance(&Browser, pQuery, Page, 7))
				return Results;
		assert(false);
		return Results;
	};
	auto Hits = Search("ИМЯ", 0);
	assert(Hits.m_Count == 3);
	assert(Hits.m_aMatches[0].m_Server == 1 && Hits.m_aMatches[1].m_Server == 3);
	assert(Hits.m_aMatches[2].m_Server == 0);
	Hits = Search("tEsT", 1);
	assert(Hits.m_Count == 125 && Hits.m_aMatches[0].m_Server == 1);
	assert(Search("missing", 0).m_Count == 0);
}
