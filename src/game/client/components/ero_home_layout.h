#ifndef GAME_CLIENT_COMPONENTS_ERO_HOME_LAYOUT_H
#define GAME_CLIENT_COMPONENTS_ERO_HOME_LAYOUT_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace EroHome
{
	struct CPlacement
	{
		int m_X = -1, m_Y = -1, m_Scale = 100;
	};
	using TLayout = std::array<CPlacement, 11>;
	inline TLayout Parse(const char *p)
	{
		TLayout Result{};
		if(!*p)
			return Result;
		for(auto &Item : Result)
		{
			int N = 0;
			if(std::sscanf(p, "%4d,%4d,%3d;%n", &Item.m_X, &Item.m_Y, &Item.m_Scale, &N) != 3 || N <= 0 || Item.m_X < -1 || Item.m_X > 1000 || Item.m_Y < -1 || Item.m_Y > 1000 || Item.m_Scale < 75 || Item.m_Scale > 140)
				return {};
			p += N;
		}
		return *p ? TLayout{} : Result;
	}
	inline std::string Serialize(const TLayout &Layout)
	{
		std::string Out;
		for(auto Item : Layout)
			Out += std::to_string(Item.m_X) + "," + std::to_string(Item.m_Y) + "," + std::to_string(Item.m_Scale) + ";";
		return Out;
	}
	inline int Position(float Start, float Range, bool Snap)
	{
		float V = std::clamp(Start, 0.f, Range);
		if(Snap)
			for(float F : {0.f, .5f, 1.f})
				if(std::abs(V - F * Range) < 6.f)
					V = F * Range;
		return int(std::round(V * 1000 / std::max(1.f, Range)));
	}
	template<class Rect>
	inline Rect Place(Rect R, Rect Screen, CPlacement P)
	{
		float W = std::min(Screen.w - 8, R.w * P.m_Scale * .01f), H = R.h * P.m_Scale * .01f;
		auto Axis = [](float Default, int Value, float Origin, float Space) {
			return Origin + 4 + (Value < 0 ? std::clamp(Default - Origin - 4, 0.f, Space) : Space * Value * .001f);
		};
		return {Axis(R.x + (R.w - W) / 2, P.m_X, Screen.x, Screen.w - 8 - W), Axis(R.y + (R.h - H) / 2, P.m_Y, Screen.y, Screen.h - 8 - H), W, H};
	}
	template<class Rect>
	inline bool Clear(const std::array<Rect, 11> &Boxes)
	{
		for(int i = 0; i < 11; i++)
			for(int j = 0; j < i; j++)
			{
				auto A = Boxes[i], B = Boxes[j];
				if(A.x < B.x + B.w && A.x + A.w > B.x && A.y < B.y + B.h && A.y + A.h > B.y)
					return false;
			}
		return true;
	}
}
#endif
