#ifndef GAME_CLIENT_COMPONENTS_ERO_STUDIO_LAYOUT_H
#define GAME_CLIENT_COMPONENTS_ERO_STUDIO_LAYOUT_H
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
namespace EroLayout
{
	// Reserved lanes keep the top toolbar, update prompt and footer reachable.
	struct CItem
	{
		int m_X = -1, m_Y = 50, m_Size = 100;
	};
	using TLayout = std::array<CItem, 5>;
	inline TLayout Parse(const char *p)
	{
		TLayout Result{};
		for(auto &I : Result)
		{
			int N = 0;
			if(std::sscanf(p, "%3d,%3d,%3d;%n", &I.m_X, &I.m_Y, &I.m_Size, &N) != 3 || !N || I.m_X < -1 || I.m_X > 100 || I.m_Y < 0 || I.m_Y > 100 || I.m_Size < 80 || I.m_Size > 110)
				return {};
			p += N;
		}
		return *p ? TLayout{} : Result;
	}
	inline std::string Serialize(const TLayout &Items)
	{
		std::string Out;
		for(auto I : Items)
			Out += std::to_string(I.m_X) + "," + std::to_string(I.m_Y) + "," + std::to_string(I.m_Size) + ";";
		return Out;
	}
	inline int Snap(int V)
	{
		for(int Point : {0, 50, 100})
			if(std::abs(Point - V) <= 4)
				return Point;
		return std::clamp(V, 0, 100);
	}
	struct CBox
	{ float x, y, w, h; };
	inline CBox Box(CItem I, int Index, float Width, float Base, int Position)
	{
		constexpr float Top[] = {54, 188, 242, 297, 352}, Height[] = {134, 50, 55, 55, 55};
		float W = std::min(Width - 32, (Index == 0 ? 132.f : Index == 1 ? Base :
										  Base * .83f) *
						       I.m_Size * .01f);
		float H = std::min(Height[Index] - 3, (Index == 0 ? 132.f : 46.f) * I.m_Size * .01f);
		float X = I.m_X < 0 ? (Width - W) * .5f + (Width - Base - 32) * (Position - 50) * .01f : 16 + (Width - W - 32) * I.m_X * .01f;
		return {std::clamp(X, 16.f, Width - 16 - W), Top[Index] + (Height[Index] - H) * I.m_Y * .01f, W, H};
	}
}
#endif
