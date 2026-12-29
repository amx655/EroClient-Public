#include <engine/gfx/sprite_quality.h>

#include <cassert>
#include <cstring>

static CImageInfo Rgba(int Width, int Height)
{
	CImageInfo Image;
	Image.m_Width = Width;
	Image.m_Height = Height;
	Image.m_Format = CImageInfo::FORMAT_RGBA;
	Image.AllocateFillZero();
	return Image;
}

int main()
{
	// Black and white transparent mattes must give the same edge color.
	for(int Matte : {0, 255})
	{
		auto Atlas = Rgba(3, 1);
		const unsigned char aPixels[] = {220, 11, 75, 255, 0, 0, 0, 0, 0, 255, 0, 255};
		std::memcpy(Atlas.m_pData, aPixels, sizeof(aPixels));
		std::memset(Atlas.m_pData + 4, Matte, 3);
		auto Crop = Rgba(2, 1);
		Crop.CopyRectFrom(Atlas, 0, 0, 2, 1, 0, 0);
		SpriteQuality::Resize(Crop, 8, 1, false);
		assert(!SpriteQuality::Prepare(Crop));
		for(int i = 0; i < 7; ++i)
			assert(!std::memcmp(Crop.m_pData + i * 4, aPixels, 3));
		assert(Crop.m_pData[3] == 255 && Crop.m_pData[31] == 0);
		SpriteQuality::Resize(Crop, 1, 1, false);
		assert(!std::memcmp(Crop.m_pData, aPixels, 3));
		assert(Crop.m_pData[3] == 128);
		assert(Atlas.m_pData[4] == Matte && Atlas.m_pData[9] == 255);
	}

	auto Sprite = Rgba(128, 64);
	for(int i = 0; i < 128 * 64; ++i)
	{
		Sprite.m_pData[4 * i] = (i / 128 + i % 128) % 2 * 255;
		Sprite.m_pData[4 * i + 3] = 255;
	}
	auto Expanded = Rgba(128, 64);
	Expanded.CopyRectFrom(Sprite, 0, 0, 128, 64, 0, 0);
	SpriteQuality::Resize(Expanded, 1024, 512, true);
	assert(SpriteQuality::Prepare(Expanded));
	assert(Expanded.m_Width == 128 && Expanded.m_Height == 64);
	assert(!std::memcmp(Sprite.m_pData, Expanded.m_pData, Sprite.DataSize()));

	// Smooth and detailed art must not lose a single visible pixel.
	auto Detail = Rgba(513, 255);
	for(size_t i = 0; i < Detail.DataSize(); ++i)
		Detail.m_pData[i] = i % 251 + 1;
	assert(!SpriteQuality::Prepare(Detail));
	for(size_t i = 0; i < Detail.DataSize(); ++i)
		assert(Detail.m_pData[i] == i % 251 + 1);
	auto Empty = Rgba(512, 512);
	assert(SpriteQuality::Prepare(Empty));
	assert(Empty.DataSize() == 4);
}
