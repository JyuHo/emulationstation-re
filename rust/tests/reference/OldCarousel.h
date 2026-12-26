#pragma once

// The C++ code of CarouselRender.cpp and CarouselUpdate.cpp before the Rust port, for carousel_parity_tests.cpp.

#include "OldLists.h"
#include "es_rust_carousel.h"
#include "math/Misc.h"

#include <cmath>
#include <vector>

enum Alignment
{
	ALIGN_LEFT = 0,
	ALIGN_CENTER = 1,
	ALIGN_RIGHT = 2,
	ALIGN_TOP = 3,
	ALIGN_BOTTOM = 4
};

enum class CarouselType : unsigned int
{
	HORIZONTAL = 0,
	VERTICAL = 1,
	VERTICAL_WHEEL = 2,
	HORIZONTAL_WHEEL = 3
};

// What the old code read from its fields
struct OldCarousel
{
	float size[2];
	float logo[2];
	float place[2];
	float camera;
	float scale;
	float scaledSpacing;
	float rotation;
	float minOpacity;
	int shown;
	int cursor;
	int count;
};

struct OldLogo
{
	int index;
	float x;
	float y;
	float scale;
	float rotation;
	int opacity;

	void translate(float byX, float byY)
	{
		x = byX;
		y = byY;
	}
};

inline void oldRange(float camera, int maxLogoCount, int count, int velocity, int& first, int& last)
{
	const int logoBuffersLeft[] = { -5, -2, -1 };
	const int logoBuffersRight[] = { 1, 2, 5 };

	int center = (int)(camera);
	int logoCount = Math::min(maxLogoCount, count);
	int bufferIndex = Math::max(0, Math::min(2, velocity + 1));
	int bufferLeft = logoBuffersLeft[bufferIndex];
	int bufferRight = logoBuffersRight[bufferIndex];

	if (logoCount == 1 && camera == 0)
	{
		bufferLeft = 0;
		bufferRight = 0;
	}

	first = center - logoCount / 2 + bufferLeft;
	last = center + logoCount / 2 + bufferRight;
}

inline std::vector<OldLogo> oldLogos(const OldCarousel& c, CarouselType type, Alignment alignment, int first, int last)
{
	const int count = c.count;
	std::vector<OldLogo> logos;

	float logoSpacing[2] = { 0.0, 0.0 };   // NB: logoSpacing will include the size of the logo itself as well!
	float xOff = 0.0;
	float yOff = 0.0;

	switch (type)
	{
	case CarouselType::VERTICAL_WHEEL:
		yOff = (c.size[1] - c.logo[1]) / 2.f - (c.camera * logoSpacing[1]);
		if (alignment == ALIGN_LEFT)
			xOff = c.logo[0] / 10.f;
		else if (alignment == ALIGN_RIGHT)
			xOff = c.size[0] - (c.logo[0] * 1.1f);
		else
			xOff = (c.size[0] - c.logo[0]) / 2.f;
		break;
	case CarouselType::VERTICAL:
		logoSpacing[1] = ((c.size[1] - (c.logo[1] * c.shown)) / (c.shown)) + c.logo[1];
		yOff = (c.size[1] - c.logo[1]) / 2.f - (c.camera * logoSpacing[1]);

		if (alignment == ALIGN_LEFT)
			xOff = c.logo[0] / 10.f;
		else if (alignment == ALIGN_RIGHT)
			xOff = c.size[0] - (c.logo[0] * 1.1f);
		else
			xOff = (c.size[0] - c.logo[0]) / 2;
		break;
	case CarouselType::HORIZONTAL_WHEEL:
		xOff = (c.size[0] - c.logo[0]) / 2 - (c.camera * logoSpacing[1]);
		if (alignment == ALIGN_TOP)
			yOff = c.logo[1] / 10;
		else if (alignment == ALIGN_BOTTOM)
			yOff = c.size[1] - (c.logo[1] * 1.1f);
		else
			yOff = (c.size[1] - c.logo[1]) / 2;
		break;
	case CarouselType::HORIZONTAL:
	default:
		logoSpacing[0] = ((c.size[0] - (c.logo[0] * c.shown)) / (c.shown)) + c.logo[0];
		xOff = (c.size[0] - c.logo[0]) / 2.f - (c.camera * logoSpacing[0]);

		if (alignment == ALIGN_TOP)
			yOff = c.logo[1] / 10.f;
		else if (alignment == ALIGN_BOTTOM)
			yOff = c.size[1] - (c.logo[1] * 1.1f);
		else
			yOff = (c.size[1] - c.logo[1]) / 2.f;
		break;
	}

	if (c.place[0] >= 0)
		xOff = c.place[0] - (type == CarouselType::HORIZONTAL ? (c.camera * logoSpacing[0]) : 0);

	if (c.place[1] >= 0)
		yOff = c.place[1] - (type == CarouselType::VERTICAL ? (c.camera * logoSpacing[1]) : 0);

	auto renderLogo = [&](int i)
	{
		int index = i % count;
		if (index < 0)
			index += count;

		OldLogo logo = {};

		if (type == CarouselType::HORIZONTAL && c.scale != 1.0f && c.scaledSpacing != 0.0f)
		{
			auto logoDiffX = ((logoSpacing[0] * c.scale) - logoSpacing[0]) / 2.0f * c.scaledSpacing;

			if (index == c.cursor)
				logo.translate(i * logoSpacing[0] + xOff, i * logoSpacing[1] + yOff);
			else if (i < c.cursor || (c.cursor == 0 && index > c.shown))
				logo.translate(i * logoSpacing[0] + xOff - logoDiffX, i * logoSpacing[1] + yOff);
			else
				logo.translate(i * logoSpacing[0] + xOff + logoDiffX, i * logoSpacing[1] + yOff);
		}
		else
			logo.translate(i * logoSpacing[0] + xOff, i * logoSpacing[1] + yOff);

		float distance = i - c.camera;

		float scale = 1.0f + ((c.scale - 1.0f) * (1.0f - std::fabs(distance)));
		scale = Math::min(c.scale, Math::max(1.0f, scale));
		scale /= c.scale;

		int opref = (Math::clamp(c.minOpacity, 0, 1) * 255);

		int opacity = (int)Math::round(opref + ((0xFF - opref) * (1.0f - std::fabs(distance))));
		opacity = Math::max((int)opref, opacity);

		logo.index = index;
		logo.scale = scale;
		logo.rotation = c.rotation * distance;
		logo.opacity = opacity;
		return logo;
	};

	std::vector<int> activePositions;
	for (int i = first; i <= last; i++)
	{
		int index = i % count;
		if (index < 0)
			index += count;

		if (index == c.cursor)
			activePositions.push_back(i);
		else
			logos.push_back(renderLogo(i));
	}

	for (auto activePos : activePositions)
		logos.push_back(renderLogo(activePos));

	return logos;
}

// CarouselLogos.cpp
inline std::vector<int> oldPrepared(int mCursor, int mMaxLogoCount, int count)
{
	std::vector<int> items;
	if (count == 0)
		return items;

	int center = mCursor;
	int logoCount = Math::min(mMaxLogoCount, count);
	int bufferLeft = -5;
	int bufferRight = 1;
	if (logoCount == 1)
	{
		bufferLeft = 0;
		bufferRight = 0;
	}

	for (int i = center - logoCount / 2 + bufferLeft; i <= center + logoCount / 2 + bufferRight; i++)
	{
		int index = i % count;
		if (index < 0)
			index += count;
		items.push_back(index);
	}
	return items;
}
