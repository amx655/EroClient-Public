// Linux host check from repository root with a configured build directory in $BUILD.
// g++ -std=c++20 -O2 -ffunction-sections -fdata-sections -Isrc -I"$BUILD/src" scripts/test_ero_market.cpp src/game/client/components/ero_market_assets.cpp src/base/mem.cpp src/base/str.cpp src/base/unicode/tolower.cpp src/base/unicode/tolower_data.cpp -Wl,--gc-sections -o "$BUILD/test_ero_market"
#include <game/client/components/ero_market_assets.h>

#include <cassert>
#include <fstream>

int main()
{
	using namespace EroMarketAssets;
	const std::string Hash = "0123456789abcdef0123456789abcdef";
	assert(CacheName("orig-" + Hash + ".png"));
	assert(CacheName(Hash + ".json"));
	assert(!CacheName("../" + Hash + ".json"));
	assert(!CacheName("orig-" + Hash + ".png.part"));
	assert(!CacheName("orig-" + Hash.substr(1) + "/.png"));
	assert(!CacheName("library.json"));
	assert(SafeRemote("/skins/test_2.png", SKIN));
	assert(!SafeRemote("/skins/../game/test.png", SKIN));
	assert(!SafeRemote("/skins/test.png.exe", SKIN));
	assert(!SafeRemote("/skins/%2e%2e/test.png", SKIN));
	assert(!SafeRemote("/skins/test.png", GAME));
	assert(Compatible(SKIN, 256, 128));
	assert(Compatible(GAME, 1024, 512));
	assert(!Compatible(GAME, 1023, 512));
	assert(!Compatible(NUM_KINDS, 512, 512));
	assert(!Compatible(SKIN, 0, 0));
	assert(!Compatible(MAPART, 4096, 2048));
	std::ifstream File("data/skins/bluekitty.png", std::ios::binary);
	uint8_t aHeader[33];
	assert(File.read(reinterpret_cast<char *>(aHeader), sizeof(aHeader)));
	int Width, Height;
	assert(PngHeader(aHeader, 33, SKIN, Width, Height));
	assert(!PngHeader(aHeader, 32, SKIN, Width, Height));
	assert(!PngHeader(aHeader, MAX_FILE + 1, SKIN, Width, Height));
	aHeader[16] = 1;
	assert(!PngHeader(aHeader, 33, SKIN, Width, Height));
	aHeader[16] = 0;
	aHeader[0] = 0;
	assert(!PngHeader(aHeader, 33, SKIN, Width, Height));
	CAsset A;
	A.m_Name = "Луна";
	A.m_Author = "Artist";
	A.m_Hash = Hash;
	A.m_Kind = SKIN;
	A.m_Id = 5;
	assert(A.Key() == "1_5" && A.Path() == "skins/ero_0123456789abcdef01.png");
	assert(Matches(A, "ЛУН") && Matches(A, "art") && !Matches(A, "sun"));
	A.m_Local = true;
	assert(A.Key() == "local_" + Hash && A.Path() == "skins/Луна.png");
	assert(Matches(A, ""));
}
