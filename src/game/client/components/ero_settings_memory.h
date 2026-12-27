#ifndef GAME_CLIENT_COMPONENTS_ERO_SETTINGS_MEMORY_H
#define GAME_CLIENT_COMPONENTS_ERO_SETTINGS_MEMORY_H

#include <algorithm>
#include <array>

namespace EroMemory
{
	enum
	{
		SECTION, APPEARANCE, ASSETS, TCLIENT, BACKGROUNDS, CHAT_FORMAT,
		MARKET_VIEW, MARKET_KIND, // Reserved IDs 8–10.
		HUD_TARGET = 11, REGION, OPTIMIZER, SESSION_PAGE, MARKET_LOCAL, MARKET_PAGE = 17, MARKET_FILTER, MARKET_SOURCE, MARKET_ORDER,
		TAB_CLASSIC, TAB_ALPHA, TAB_SCALE, TAB_NO_CLANS, TAB_NO_FLAGS, TAB_OPEN, FOLDER,
		FLAGS = 32, PINS = 96, SCROLL = 192, FOLDER_PAGE = 96, PAGE_COUNT = FOLDER_PAGE + 120, LAST_ROUTE = SCROLL + PAGE_COUNT * 6, HUD_DRAFT = LAST_ROUTE + 8, COUNT = HUD_DRAFT + 130
	};
	inline std::array<int, COUNT> Values{};

	inline void Load(int Id, int Value)
	{
		if(Id == ASSETS && Value > 5)
			return;
		if(Id >= 0 && Id < COUNT && Value >= 0 && Value <= (Id >= SCROLL ? 10000000 : Id >= FLAGS ? 1 : 100000))
			Values[Id] = Value;
	}

	inline int &Index(int Id, int Max)
	{
		int &Value = Values[Id];
		Value = std::clamp(Value, 0, Max);
		return Value;
	}

	// Store differences so new installs have the intended initial layout.
	inline bool Flag(int Id, bool Default = false) { return Default != (Values[FLAGS + Id] != 0); }
	inline void Set(int Id, bool Value, bool Default = false) { Values[FLAGS + Id] = Value != Default; }

	// Zero is the unset value in the persisted settings memory.
	inline bool EroTab() { return !Values[TAB_CLASSIC]; }
	inline int TabOpacity() { return Values[TAB_ALPHA] ? std::clamp(Values[TAB_ALPHA] - 1, 0, 100) : 55; }
	inline int TabScale() { return Values[TAB_SCALE] ? std::clamp(Values[TAB_SCALE], 70, 135) : 100; }

	inline int ResetValue(int Value, int Default, int Bit)
	{
		return Bit ? (Value & ~Bit) | (Default & Bit) : Default;
	}

	inline int ScrollUnits(float Position)
	{
		return int(std::clamp(Position, 0.f, 625000.f) * 16 + .5f);
	}

	struct CScope
	{
		inline static int Page = -1, Next = 0;
		int m_Previous = Page, m_Next = Next;
		explicit CScope(int Key) { Select(Key); }
		~CScope() { Page = m_Previous; Next = m_Next; }
		static void Select(int Key) { Page = Key; Next = 0; }
		static int Slot()
		{
			return Page < 0 || Page >= PAGE_COUNT || Next >= 6 ? -1 : SCROLL + Page * 6 + Next++;
		}
	};
}
#endif
