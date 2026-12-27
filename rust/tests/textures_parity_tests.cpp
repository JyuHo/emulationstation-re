// Compares when the pictures on the screen are read again, and the memory they take, in Rust with the C++ code it
// replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldTextures.h"

#include "es_rust.h"

#include <array>
#include <cstdio>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	// How many times each answer was seen: a rule that always gives the same one is not tested
	std::array<std::array<size_t, 2>, 6> answers{};

	void check(size_t rule, const OldTexture& texture, float width, float height, bool old, bool now)
	{
		static const char* RULES[] = { "limit used", "enough pixels", "new limit", "drawing", "picture", "next size" };
		++answers[rule][old ? 1 : 0];
		if (old != now && ++failures <= 10)
			printf("FAILED %s: %d, now %d. In memory %d x %d, file %f x %f, limit %f x %f, asked %f x %f\n", RULES[rule], old, now, texture.mSize.x(), texture.mSize.y(),
			    texture.mPhysicalSize.x(), texture.mPhysicalSize.y(), texture.mMaxSize.x(), texture.mMaxSize.y(), width, height);
	}

	// Often equal or close to another one, or very small
	float length()
	{
		const float decimals = below(2) == 0 ? 0.0f : static_cast<float>(below(1000)) / 1000.0f;
		switch (below(6))
		{
		case 0:
			return static_cast<float>(below(4)) + decimals;
		case 1:
			return static_cast<float>(1078 + below(5)) + decimals;
		case 2:
			return static_cast<float>(1918 + below(5)) + decimals;
		case 3:
			return static_cast<float>(below(12)) * 100.0f + decimals;
		default:
			return static_cast<float>(below(2500)) + decimals;
		}
	}

	Vector2f area()
	{
		return below(8) == 0 ? Vector2f(0, 0) : Vector2f(length(), length());
	}

	EsPictureLimit limitOf(const MaxSizeInfo& maxSize)
	{
		return { maxSize.x(), maxSize.y(), maxSize.externalZoom() };
	}

	bool isSame(const MaxSizeInfo& maxSize, const EsPictureLimit& limit)
	{
		return maxSize.x() == limit.width && maxSize.y() == limit.height && maxSize.externalZoom() == limit.covers;
	}

	OldTexture makeTexture()
	{
		OldTexture texture;
		texture.screen = below(8) == 0 ? Vector2i(0, 0) : below(3) == 0 ? Vector2i(640, 480) : Vector2i(1920, 1080);
		texture.mScalable = below(2) == 0;
		texture.loaded = below(4) != 0;
		texture.mMaxSize = MaxSizeInfo(area(), below(2) == 0);
		texture.mPhysicalSize = area();
		texture.mScalableMinimumSize = below(2) == 0 ? texture.mPhysicalSize : area();
		// Not read yet, whole, smaller with the same shape, or anything else
		const float scale = below(2) == 0 ? 1.0f : static_cast<float>(below(1000)) / 1000.0f;
		const Vector2f size = below(4) == 0 ? area() : texture.mPhysicalSize * scale;
		texture.mSize = below(8) == 0 ? Vector2i(0, 0) : Vector2i(static_cast<int>(Math::round(size.x())), static_cast<int>(Math::round(size.y())));
		return texture;
	}

	void checkTexture()
	{
		OldTexture texture = makeTexture();
		const EsPixels size = { texture.mSize.x(), texture.mSize.y() };
		const EsArea own = { texture.mPhysicalSize.x(), texture.mPhysicalSize.y() };
		const EsPixels screen = { texture.screen.x(), texture.screen.y() };
		EsPictureLimit limit = limitOf(texture.mMaxSize);

		for (const bool copies : { false, true })
			if (texture.memory(copies) != es_texture_bytes(size, copies) && ++failures <= 10)
				printf("FAILED memory of %d x %d\n", size.width, size.height);

		check(0, texture, 0, 0, texture.usesLimit(), es_texture_uses_limit(limit, screen));
		check(1, texture, 0, 0, texture.isMaxSizeValid(), es_texture_has_enough_pixels(size, own, limit));

		const MaxSizeInfo asked(below(6) == 0 ? texture.mMaxSize.size() : area(), below(2) == 0);
		OldTexture limited = texture;
		limited.setMaxSize(asked);
		const EsPictureLimit newLimit = es_texture_takes_limit(own, limit, limitOf(asked)) ? limitOf(asked) : limit;
		check(2, texture, asked.x(), asked.y(), !isSame(limited.mMaxSize, limit), !isSame(texture.mMaxSize, newLimit));
		check(5, texture, asked.x(), asked.y(), true, isSame(limited.mMaxSize, newLimit));

		const Vector2f shown = below(6) == 0 ? texture.mPhysicalSize : area();
		OldTexture grown = texture;
		const bool old = grown.rasterizeAt(shown.x(), shown.y());
		if (texture.mScalable)
		{
			const Vector2f now = texture.loaded ? texture.mPhysicalSize : texture.mScalableMinimumSize;
			EsArea next = { texture.mScalableMinimumSize.x(), texture.mScalableMinimumSize.y() };
			check(3, texture, shown.x(), shown.y(), old, es_texture_grow_drawing({ now.x(), now.y() }, { shown.x(), shown.y() }, &next));
			check(5, texture, shown.x(), shown.y(), true, grown.mScalableMinimumSize.x() == next.width && grown.mScalableMinimumSize.y() == next.height);
		}
		else
		{
			check(4, texture, shown.x(), shown.y(), old, es_texture_grow_picture(size, own, { shown.x(), shown.y() }, screen, &limit));
			check(5, texture, shown.x(), shown.y(), true, isSame(grown.mMaxSize, limit));
		}
	}
}   // namespace

const MaxSizeInfo MaxSizeInfo::Empty;

int main()
{
	for (int i = 0; i < 1000000; ++i)
		checkTexture();

	for (size_t rule = 0; rule < 5; ++rule)
		if ((answers[rule][0] < 1000 || answers[rule][1] < 1000) && ++failures)
			printf("FAILED rule %zu: only %zu and %zu\n", rule, answers[rule][0], answers[rule][1]);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
