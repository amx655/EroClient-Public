#include <game/client/components/ero_home_layout.h>

#include <cassert>
struct Rect
{ float x, y, w, h; };
int main()
{
	using namespace EroHome;
	TLayout Layout{};
	Layout[10] = {1000, 500, 140};
	assert(Serialize(Parse(Serialize(Layout).c_str())) == Serialize(Layout));
	assert(Parse("1000,500,140;")[0].m_X == -1);
	assert(Parse(("9999" + Serialize(Layout)).c_str())[0].m_X == -1);
	assert(Position(-30, 500, true) == 0 && Position(248, 500, true) == 500 && Position(248, 500, false) == 496 && Position(520, 500, true) == 1000);
	for(float Width : {800.f, 1066.f, 1440.f})
	{
		auto R = Place(Rect{0, 0, 310, 60}, Rect{0, 0, Width, 600}, Layout[10]);
		assert(std::abs(R.x + R.w - Width + 4) < .01 && std::abs(R.y + R.h / 2 - 300) < .01);
	}
	std::array<Rect, 11> Boxes{};
	for(int i = 0; i < 11; ++i)
		Boxes[i] = {float(i * 30), 0, 30, 20};
	assert(Clear(Boxes));
	Boxes.back().x = 10;
	assert(!Clear(Boxes));
}
