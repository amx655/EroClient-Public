#include <game/client/components/ero_pack.h>
#include <cassert>

int main()
{
	using namespace EroPack;
	std::string Bytes(Magic);
	assert(!Append(Bytes, "", 100));
	assert(!Append(Bytes, "too long", 3));
	assert(Append(Bytes, "manifest", 8));
	assert(Append(Bytes, std::string("a\0b", 3), 3));
	Seal(Bytes);
	std::string_view In = Bytes;
	std::string Block;
	assert(Open(In));
	assert(!Take(In, Block, 7));
	assert(Take(In, Block, 8) && Block == "manifest");
	assert(Take(In, Block, 3) && Block == std::string("a\0b", 3));
	assert(In.empty() && !Take(In, Block, 1));
	for(size_t I = 0; I < Bytes.size(); ++I)
	{
		In = std::string_view(Bytes).substr(0, I);
		assert(!Open(In));
		Bytes[I] ^= 1;
		In = Bytes;
		assert(!Open(In));
		Bytes[I] ^= 1;
	}
	In = "\xff\xff\xff\xff";
	assert(!Take(In, Block, MaxSize));
	std::string Full(MaxSize, 'x');
	assert(!Append(Full, "x", 1));
	Full.push_back('x');
	In = Full;
	assert(!Open(In));
}
