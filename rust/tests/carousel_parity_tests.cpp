// Compares the logos of a carousel in Rust with the C++ code they replaced: CarouselRender.cpp and CarouselUpdate.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "ComponentState.h"
#include "WidgetRecorder.h"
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

	struct Carousels
	{
		OldCarousel old = {};
		int velocity = 0;
		ComponentState now;
		EsCarouselOptions* options;
		CarouselType type = CarouselType::VERTICAL;
		Alignment alignment = ALIGN_CENTER;

		Carousels()
		    : options(es_carousel_init(now.get()))
		{
			check(options->scale == 1.2f && options->rotation == 7.5f && options->shown == 3 && options->minOpacity == 0.5f && options->place[0] == -1.0f && options->place[1] == -1.0f, "default options");
			check(options->kind == static_cast<uint8_t>(type) && options->side == EsCarouselSide::Center && options->color == 0 && options->colorEnd == 0 && !options->isHorizontal && options->scaledSpacing == 0.0f, "default look");

			old.size[0] = 1.0f + size(3000);
			old.size[1] = 1.0f + size(2000);
			std::copy_n(old.size, 2, now->place.size);
			setOptions();
			old.count = 1 + below(30);
			old.cursor = below(old.count);
			old.camera = below(2) == 0 ? static_cast<float>(old.cursor) : size(old.count + 2) - 1.0f;
			es_carousel_set_camera(now.get(), old.camera);
			tell();
		}

		void setOptions()
		{
			for (int i = 0; i < 2; ++i)
			{
				old.logo[i] = options->logo[i] = size(2000);
				old.place[i] = options->place[i] = below(3) == 0 ? size(1000) : -1.0f;
			}
			old.scale = options->scale = below(4) == 0 ? 1.0f : 0.5f + size(3);
			old.scaledSpacing = options->scaledSpacing = below(2) == 0 ? 0.0f : size(2);
			old.rotation = options->rotation = size(90);
			old.minOpacity = options->minOpacity = static_cast<float>(below(11)) / 10.0f;
			old.shown = options->shown = 1 + below(12);
			options->kind = static_cast<uint8_t>(below(4));
			options->side = static_cast<EsCarouselSide>(below(3));
			options->color = below(2) == 0 ? 0 : generator();
			options->colorEnd = below(2) == 0 ? 0 : generator();
			options->isHorizontal = below(2) == 0;

			type = static_cast<CarouselType>(options->kind);
			const bool isVertical = type == CarouselType::VERTICAL || type == CarouselType::VERTICAL_WHEEL;
			alignment = ALIGN_CENTER;
			if (options->side == EsCarouselSide::Start)
				alignment = isVertical ? ALIGN_LEFT : ALIGN_TOP;
			else if (options->side == EsCarouselSide::End)
				alignment = isVertical ? ALIGN_RIGHT : ALIGN_BOTTOM;
		}

		void tell()
		{
			es_carousel_set_items(now.get(), old.count, old.cursor, velocity);
		}

		void checkCamera(const std::string& what)
		{
			check(old.camera == es_carousel_camera(now.get()), what);
			check((old.camera != static_cast<float>(old.cursor)) == es_carousel_is_away(now.get()), what + ": away");
		}

		void checkLogos()
		{
			velocity = below(9) - 4;
			tell();
			int first = 0;
			int last = 0;
			oldRange(old.camera, old.shown, old.count, velocity, first, last);
			int32_t seen[2];
			es_carousel_seen(now.get(), seen);
			check(seen[0] == ((first % old.count) + old.count) % old.count && seen[1] == Math::min(old.count, last - first + 1), "the items that are seen");

			std::vector<int> prepared;
			es_carousel_prepared(now.get(), &prepared, [](void* out, int32_t item)
			    { static_cast<std::vector<int>*>(out)->push_back(item); });
			check(prepared == oldPrepared(old.cursor, old.shown, old.count), "the items to prepare");

			const std::vector<OldLogo> logos = oldLogos(old, type, alignment, first, last);
			std::vector<EsCarouselLogo> result;
			es_carousel_logos(now.get(), &result, [](void* out, const EsCarouselLogo* logo)
			    { static_cast<std::vector<EsCarouselLogo>*>(out)->push_back(*logo); });
			check(result.size() == logos.size(), "the number of logos");
			for (size_t i = 0; i < result.size() && i < logos.size(); ++i)
			{
				check(result[i].item == logos[i].index, "the order of the logos");
				check(result[i].x == logos[i].x && result[i].y == logos[i].y, "the place of a logo");
				check(result[i].scale == logos[i].scale && result[i].rotation == logos[i].rotation, "the size of a logo");
				check(result[i].opacity == static_cast<unsigned char>(logos[i].opacity), "the opacity of a logo");
			}
		}

		// As CarouselComponent::moveToCursor
		void move()
		{
			old.cursor = below(old.count);
			tell();
			const auto count = static_cast<float>(old.count);
			const float from = old.camera;
			const float to = OldLists::nearest(from, static_cast<float>(old.cursor), count);
			const bool slides = below(3) != 0;
			es_carousel_aim(now.get());
			for (int i = 0; i < 3; ++i)
			{
				const float time = i == 2 ? 1.0f : static_cast<float>(below(1001)) / 1000.0f;
				old.camera = slides ? OldLists::slide(from, to, count, time) : to;
				es_carousel_go(now.get(), time, slides);
				checkCamera("the move");
			}
		}

		void mouse()
		{
			const bool isHorizontal = type == CarouselType::HORIZONTAL || type == CarouselType::HORIZONTAL_WHEEL;
			const bool isWheel = type == CarouselType::HORIZONTAL_WHEEL || type == CarouselType::VERTICAL_WHEEL;
			int from[2] = { below(900), below(900) };
			int pressed = old.cursor;
			es_carousel_press(now.get(), from[0], from[1]);
			for (int moves = below(3); moves > 0; --moves)
			{
				const int to[2] = { below(900), below(900) };
				const int axis = isHorizontal ? 0 : 1;
				const int item = OldLists::dragCarousel(old.camera, from[axis] - to[axis], old.size[axis], old.shown, isWheel, old.count);
				const int result = es_carousel_drag(now.get(), to[0], to[1]);
				if (item < 0 || item >= old.count || old.camera < 0.0f || old.camera > static_cast<float>(old.count))
				{
					// The old code went out of the list when a move was longer than the carousel
					check(result >= -1 && result < old.count, "an item after a long move");
					es_carousel_set_camera(now.get(), old.camera = static_cast<float>(old.cursor));
					es_carousel_release(now.get());
					return;
				}
				check(result == (item == old.cursor ? -1 : item), "the item under the mouse");
				pressed = -1;
				old.cursor = item;
				std::copy_n(to, 2, from);
				tell();
				checkCamera("the mouse");
			}
			if (below(4) == 0)
				old.cursor = below(old.count);
			tell();
			check((pressed == old.cursor) == es_carousel_release(now.get()), "a click");
			check(!es_carousel_release(now.get()) && es_carousel_drag(now.get(), 0, 0) == -1, "the button once it is released");
			checkCamera("after the mouse");
		}

		void draw()
		{
			WidgetRecorder recorder;
			recorder.isOnScreen = below(6) != 0;
			recorder.render(now.get(), 10.0f, 20.0f);
			std::vector<Drawing> drawings;
			if (recorder.isOnScreen)
			{
				drawings.push_back({ '[', { 10.0f, 20.0f, Math::round(old.size[0]), Math::round(old.size[1]) }, {} });
				drawings.push_back({ 'm', { 10.0f, 20.0f }, {} });
				if (options->color != 0 || options->colorEnd != 0)
					drawings.push_back({ 'g', { 0.0f, 0.0f, old.size[0], old.size[1], static_cast<float>(options->isHorizontal), static_cast<float>(ES_BLEND_NORMAL) }, { options->color, options->colorEnd } });
				drawings.push_back({ 'c', { 10.0f, 20.0f }, {} });
				drawings.push_back({ ']', {}, {} });
			}
			check(drawings == recorder.drawings, "the drawing");
		}
	};

	void checkCarousel()
	{
		Carousels carousels;
		carousels.checkLogos();
		for (int i = 0; i < 3; ++i)
		{
			const int change = below(3);
			if (change == 0)
				carousels.setOptions();
			else if (change == 1)
				carousels.move();
			else
				carousels.mouse();
			carousels.checkLogos();
			carousels.draw();
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 80000; ++i)
		checkCarousel();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
