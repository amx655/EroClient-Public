// g++ -std=c++20 -ffunction-sections -Isrc scripts/test_ero_kog_catalog.cpp src/base/{str,mem}.cpp -Wl,--gc-sections -o /tmp/kog-test
#include <game/client/components/ero_kog_catalog.h>
#include <cassert>
#include <fstream>
int main(int argc, char **argv)
{
	using namespace EroFinish;
	std::string Card = R"(<div class="card mb-4 box-shadow"><h4 class="my-0 font-weight-normal">Test &amp; Map</h4><li class="list-group-item">)";
	for(int i = 0; i < 5; ++i)
		Card += i < 2 ? R"(<i class="bi bi-star-fill"></i>)" : R"(<i class="bi bi-star"></i>)";
	Card += R"(</li><li class="list-group-item">Hard</li><li class="list-group-item">12 points</li><li class="list-group-item">Author</li><div class="card-footer"></div></div>)";
	auto C = ParseCatalog(Card, 1);
	assert(C && C->m_Maps.size() == 1);
	const auto &Info = C->m_Maps.at("Test & Map");
	assert(Info.m_Author == "Author" && Info.m_Category == "Hard" && Info.m_Stars == 2 && Info.m_Cost == 12);
	assert(!ParseCatalog("Service unavailable", 1));
	assert(!ParseCatalog(Card + Card, 1));
	assert(!ParseCatalog(Card.substr(0, Card.size() - 14), 1));
	assert(!ParseCatalog(std::string(Card).replace(Card.find("12 points"), 2, "bad"), 1));
	assert(!ParseCatalog(std::string(Card).replace(Card.find("bi-star-fill"), 12, "changed"), 1));
	if(argc == 2)
	{
		std::ifstream File(argv[1]);
		std::string Body((std::istreambuf_iterator<char>(File)), {});
		auto Live = ParseCatalog(Body, 1);
		assert(Live && Live->m_Maps.count("001"));
	}
}
