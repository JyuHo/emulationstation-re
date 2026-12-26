// Compares the tiles of the grids in Rust with the C++ code they replaced: GridTileResize.cpp and GridTileSelect.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float size(int limit)
	{
		return static_cast<float>(below(limit * 7)) / 7.0f;
	}

	// From 0 to 1, that are there often
	float part()
	{
		return below(6) == 0 ? static_cast<float>(below(2)) : static_cast<float>(below(1000)) / 999.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// GridTileComponent::resize
	void checkTile()
	{
		const float tile[2] = { size(900), size(900) };
		const float padding[4] = { size(40), size(40), size(40), size(40) };
		const float labelSize = part();
		const bool labelVisible = below(3) != 0;
		const bool labelMerged = below(3) == 0;
		const bool isDefaultImage = below(3) == 0;

		float height = (int)(tile[1] * labelSize);
		const float labelHeight = height;
		if (!labelVisible || labelMerged)
			height = 0;
		const float topPadding = padding[1];
		const float bottomPadding = std::max(padding[3], height);
		float imageOffset[2] = { padding[0], padding[1] };
		float imageSize[2] = { tile[0] - padding[0] - padding[2], tile[1] - topPadding - bottomPadding };
		if (isDefaultImage)
		{
			imageOffset[0] += imageSize[0] * 0.05;
			imageSize[0] *= 0.90;
		}

		const EsTile now = { { tile[0], tile[1] }, { padding[0], padding[1], padding[2], padding[3] }, labelSize, labelVisible && !labelMerged, isDefaultImage };
		EsTilePlaces places = es_tile_places(&now);
		check(std::equal(imageOffset, imageOffset + 2, places.place) && std::equal(imageSize, imageSize + 2, places.size), "the place of the picture");
		check(places.labelHeight == labelHeight && places.labelRoom == height && places.bottom == bottomPadding, "the label");

		// The picture can find its own size
		if (below(2) == 0)
			for (float* number : { &imageOffset[0], &imageOffset[1], &imageSize[0], &imageSize[1] })
				*number = size(500);
		std::copy(imageOffset, imageOffset + 2, places.place);
		std::copy(imageSize, imageSize + 2, places.size);

		const float selected[2] = { size(40), size(40) };
		const auto around = static_cast<EsTileAround>(below(3));
		float bkPosition[2] = { 0, 0 };
		float bkSize[2] = { tile[0], tile[1] };
		if (around == EsTileAround::TileWithoutLabel)
			bkSize[1] = tile[1] - bottomPadding + topPadding;
		else if (around == EsTileAround::Picture)
		{
			for (int i = 0; i < 2; ++i)
			{
				bkPosition[i] = imageOffset[i] - selected[i];
				bkSize[i] = imageSize[i] + 2 * selected[i];
			}
		}
		float background[4];
		es_tile_background(tile, &places, topPadding, selected, around, background);
		check(std::equal(bkPosition, bkPosition + 2, background) && std::equal(bkSize, bkSize + 2, background + 2), "the background");

		const float mPosition[2] = { size(2000), size(2000) };
		const float mAnimPosition[2] = { size(2000), size(2000) };
		const float mSelectedZoomPercent = part();
		float x = mPosition[0] + bkPosition[0];
		float y = mPosition[1] + bkPosition[1];
		x = mAnimPosition[0] * (1.0 - mSelectedZoomPercent) + x * mSelectedZoomPercent;
		y = mAnimPosition[1] * (1.0 - mSelectedZoomPercent) + y * mSelectedZoomPercent;
		es_tile_slide(mAnimPosition, mPosition, mSelectedZoomPercent, background);
		check(background[0] == x - mPosition[0] && background[1] == y - mPosition[1], "the background that moves");
	}

	// mixVectors and mixFloat
	void checkMix()
	{
		const size_t count = 1 + below(4);
		const float percent = part();
		float def[4];
		float sel[4];
		for (size_t i = 0; i < count; ++i)
		{
			def[i] = size(300) - 100.0f;
			sel[i] = size(300) - 100.0f;
		}
		if (below(4) == 0)
			std::copy(def, def + count, sel);

		float now[4];
		std::copy(def, def + count, now);
		es_tile_mix(now, sel, count, percent);

		const bool isSame = std::equal(def, def + count, sel);
		for (size_t i = 0; i < count; ++i)
		{
			float mixed = def[i] * (1.0 - percent) + sel[i] * percent;
			if (isSame || percent == 0)
				mixed = def[i];
			else if (percent == 1)
				mixed = sel[i];
			check(now[i] == mixed, "between two looks");
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 1000000; ++i)
	{
		checkTile();
		checkMix();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
