#include "../src/game/client/components/ero_studio_layout.h"

#include <cassert>
int main()
{
	using namespace EroLayout;
	TLayout Items{};
	Items[0] = {100, 0, 110};
	auto Saved = Serialize(Items);
	assert(Serialize(Parse(Saved.c_str())) == Saved);
	for(auto Invalid : {"100,0,110;", "100,0,999;", "100,0,110;quit", ""})
		assert(Parse(Invalid)[0].m_X == -1);
	assert(Parse((Saved + ";exec").c_str())[0].m_X == -1);
	assert(Snap(48) == 50 && Snap(96) == 100 && Snap(3) == 0 && Snap(37) == 37);
	for(float W : {450.f, 800.f, 1066.f, 1400.f, 2133.f})
		for(int X : {-1, 0, 50, 100})
			for(int Y : {0, 50, 100})
				for(int Size : {80, 100, 110})
					for(int Position : {0, 50, 100})
					{
						float Bottom = 48;
						for(int i = 0; i < 5; i++)
						{
							auto B = Box({X, Y, Size}, i, W, std::min(W - 32, 507.f), Position);
							assert(B.x >= 15.99f && B.x + B.w <= W - 15.99f && B.y >= Bottom && B.h > 0);
							Bottom = B.y + B.h;
						}
						assert(Bottom < 423);
					}
}
