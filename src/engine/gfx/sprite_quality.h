#ifndef ENGINE_GFX_SPRITE_QUALITY_H
#define ENGINE_GFX_SPRITE_QUALITY_H

#include <engine/image.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace SpriteQuality
{
// Only hard masks with a small visible palette opt into nearest filtering.
// Hidden RGB values from PNG exporters must not affect classification.
inline bool PixelArt(const CImageInfo &Image)
{
	unsigned aColors[64]{};
	int Count = 0;
	for(size_t i = 0; i < Image.m_Width * Image.m_Height; ++i)
	{
		const auto *p = Image.m_pData + 4 * i;
		if(!p[3])
			continue;
		if(p[3] != 255)
			return false;
		const unsigned Color = (p[0] << 16) | (p[1] << 8) | p[2];
		if(std::find(aColors, aColors + Count, Color) == aColors + Count)
		{
			if(Count == 64)
				return false;
			aColors[Count++] = Color;
		}
	}
	return true;
}

// Only fully transparent texels change. Compute from nonzero alpha so the
// result is independent of iteration order and never crosses a sprite boundary.
inline void ProtectEdges(CImageInfo &Image)
{
	const int W = Image.m_Width, H = Image.m_Height;
	for(int y = 0; y < H; ++y)
		for(int x = 0; x < W; ++x)
		{
			auto *p = Image.m_pData + 4 * (y * W + x);
			if(p[3])
				continue;
			int Weight = 0, aSum[3]{};
			for(int j = std::max(0, y - 1); j <= std::min(H - 1, y + 1); ++j)
				for(int i = std::max(0, x - 1); i <= std::min(W - 1, x + 1); ++i)
				{
					const auto *q = Image.m_pData + 4 * (j * W + i);
					Weight += q[3];
					for(int k = 0; k < 3; ++k)
						aSum[k] += q[k] * q[3];
				}
			if(Weight)
				for(int k = 0; k < 3; ++k)
					p[k] = (aSum[k] + Weight / 2) / Weight;
		}
}

// Pixel-center sampling. For smooth art work in premultiplied alpha, then
// return to straight RGBA as expected by PNG and the client blend state.
inline void Resize(CImageInfo &Image, int Width, int Height, bool Nearest)
{
	const int W = Image.m_Width, H = Image.m_Height;
	if(Image.m_Format != CImageInfo::FORMAT_RGBA || W <= 0 || H <= 0 || Width <= 0 || Height <= 0 || (W == Width && H == Height))
		return;
	CImageInfo Out;
	Out.m_Format = CImageInfo::FORMAT_RGBA;
	Out.m_Width = Width;
	Out.m_Height = Height;
	Out.Allocate();
	for(int y = 0; y < Height; ++y)
		for(int x = 0; x < Width; ++x)
		{
			auto *p = Out.m_pData + 4 * (y * Width + x);
			const float U = (x + .5f) * W / Width, V = (y + .5f) * H / Height;
			if(Nearest)
			{
				std::memcpy(p, Image.m_pData + 4 * (int(V) * W + int(U)), 4);
				continue;
			}
			// Area coverage on reduction, bilinear on enlargement.
			const float RX = .5f * std::max(1.f, float(W) / Width);
			const float RY = .5f * std::max(1.f, float(H) / Height);
			float Alpha = 0, Area = 0, aRgb[3]{};
			for(int j = std::max(0, int(V - RY)); j < H && j < V + RY; ++j)
				for(int i = std::max(0, int(U - RX)); i < W && i < U + RX; ++i)
				{
					const float Weight = (std::min(i + 1.f, U + RX) - std::max(float(i), U - RX)) *
						(std::min(j + 1.f, V + RY) - std::max(float(j), V - RY));
					const auto *q = Image.m_pData + 4 * (j * W + i);
					Area += Weight;
					Alpha += Weight * q[3];
					for(int k = 0; k < 3; ++k)
						aRgb[k] += Weight * q[3] * q[k];
				}
			p[3] = std::clamp(std::lround(Alpha / Area), 0L, 255L);
			for(int k = 0; k < 3; ++k)
				p[k] = p[3] ? std::clamp(std::lround(aRgb[k] / Alpha), 0L, 255L) : 0;
		}
	Image.Free();
	Image = std::move(Out);
}

// Lossless for nearest sampling: collapse only exact 2x replicas. Never
// reduce detailed images or change atlas dimensions on disk.
inline bool Prepare(CImageInfo &Image)
{
	if(Image.m_Format != CImageInfo::FORMAT_RGBA || !Image.m_Width || !Image.m_Height)
		return false;
	if(!PixelArt(Image))
	{
		ProtectEdges(Image);
		return false;
	}
	while(Image.m_Width % 2 == 0 && Image.m_Height % 2 == 0)
	{
		const size_t W = Image.m_Width;
		for(size_t y = 0; y < Image.m_Height; y += 2)
		{
			const auto *p = Image.m_pData + 4 * y * W;
			if(std::memcmp(p, p + W * 4, W * 4))
				return true;
			for(size_t x = 0; x < W; x += 2)
				if(std::memcmp(p + 4 * x, p + 4 * x + 4, 4))
					return true;
		}
		Resize(Image, W / 2, Image.m_Height / 2, true);
	}
	return true;
}
}
#endif
