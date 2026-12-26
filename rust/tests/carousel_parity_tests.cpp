// Compares the logos of a carousel in Rust with the C++ code they replaced: CarouselRender.cpp and CarouselUpdate.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldCarousel.h"

#include <cstdio>
#include <random>
#include <string>
#include <vector>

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

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void checkCarousel()
	{
		EsCarousel carousel = {};
		for (float* sizes : { carousel.size, carousel.logo })
		{
			sizes[0] = size(3000);
			sizes[1] = size(2000);
		}
		carousel.place[0] = below(3) == 0 ? size(1000) : -1.0f;
		carousel.place[1] = below(3) == 0 ? size(1000) : -1.0f;
		carousel.count = 1 + below(30);
		carousel.cursor = below(carousel.count);
		carousel.camera = below(2) == 0 ? static_cast<float>(carousel.cursor) : size(carousel.count + 2) - 1.0f;
		carousel.scale = below(4) == 0 ? 1.0f : 0.5f + size(3);
		carousel.scaledSpacing = below(2) == 0 ? 0.0f : size(2);
		carousel.rotation = size(90);
		carousel.minOpacity = static_cast<float>(below(11)) / 10.0f;
		carousel.shown = 1 + below(12);
		carousel.kind = static_cast<uint8_t>(below(4));
		carousel.side = static_cast<EsCarouselSide>(below(3));

		const auto type = static_cast<CarouselType>(carousel.kind);
		const bool isVertical = type == CarouselType::VERTICAL || type == CarouselType::VERTICAL_WHEEL;
		Alignment alignment = ALIGN_CENTER;
		if (carousel.side == EsCarouselSide::Start)
			alignment = isVertical ? ALIGN_LEFT : ALIGN_TOP;
		else if (carousel.side == EsCarouselSide::End)
			alignment = isVertical ? ALIGN_RIGHT : ALIGN_BOTTOM;

		const int velocity = below(9) - 4;
		int first = 0;
		int last = 0;
		oldRange(carousel.camera, carousel.shown, carousel.count, velocity, first, last);
		const EsCarouselRange range = es_carousel_range(carousel.camera, carousel.shown, carousel.count, velocity);
		check(range.first == first && range.last == last, "the places to draw");

		const std::vector<OldLogo> old = oldLogos(carousel, type, alignment, first, last);
		std::vector<EsCarouselLogo> now;
		es_carousel_logos(&carousel, range, &now, [](void* out, const EsCarouselLogo* logo)
		    { static_cast<std::vector<EsCarouselLogo>*>(out)->push_back(*logo); });
		check(now.size() == old.size(), "the number of logos");
		for (size_t i = 0; i < now.size() && i < old.size(); ++i)
		{
			check(now[i].item == old[i].index, "the order of the logos");
			check(now[i].x == old[i].x && now[i].y == old[i].y, "the place of a logo");
			check(now[i].scale == old[i].scale && now[i].rotation == old[i].rotation, "the size of a logo");
			check(now[i].opacity == static_cast<unsigned char>(old[i].opacity), "the opacity of a logo");
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 300000; ++i)
		checkCarousel();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
