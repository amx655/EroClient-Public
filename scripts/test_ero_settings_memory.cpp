#include <game/client/components/ero_settings_memory.h>

#include <cassert>

int main()
{
	using namespace EroMemory;
	static_assert(HUD_TARGET == 11 && MARKET_LOCAL == 15 && MARKET_PAGE == 17 && FOLDER == 27);
	assert(CScope::Slot() == -1);
	int ScrollKey;
	{
		CScope Main(19);
		ScrollKey = CScope::Slot();
		{
			CScope Pins(67);
			assert(CScope::Slot() != ScrollKey);
		}
		assert(CScope::Slot() == ScrollKey + 1);
	}
	assert(CScope::Slot() == -1);
	Index(SECTION, 11) = 3;
	Index(FOLDER, 119) = 35;
	for(int Page = 0; Page < 120; ++Page)
	{
		CScope Folder(FOLDER_PAGE + Page);
		for(int Slot = 0; Slot < 6; ++Slot)
		{
			const int Key = CScope::Slot();
			assert(Key == SCROLL + (FOLDER_PAGE + Page) * 6 + Slot);
			Load(Key, Key);
		}
	}
	Values[ScrollKey] = ScrollUnits(324.25f);
	Values[PINS + 19] = 1;
	Set(0, false, true);
	Set(2, true);
	Set(4, true);
	Set(63, true);
	const auto Saved = Values;
	Values.fill(0);
	for(int i = 0; i < COUNT; ++i)
		if(Saved[i])
			Load(i, Saved[i]);
	assert(Index(SECTION, 11) == 3 && Values[PINS + 19]);
	assert(!Flag(0, true) && Flag(2) && Flag(4) && Flag(63));
	assert(Values[ScrollKey] / 16.f == 324.25f);
	assert(Values[ScrollKey + 6] == 0 && ScrollUnits(-1.f) == 0);
	Load(-1, 1);
	Load(COUNT, 1);
	Load(PINS, 5);
	Load(ASSETS, 6);
	Load(ScrollKey, -200);
	assert(Values == Saved);
	assert(ResetValue(16, 127, 2) == 18);
	assert(ResetValue(31, 0, 4) == 27);
	assert(ResetValue(110, 90, 0) == 90);
}
