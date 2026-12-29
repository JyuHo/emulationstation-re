// Compares the busy box and the animation component, now written in Rust, with the C++ code they replaced
// (reference/OldBusy.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldBusy.h"

#include "ComponentState.h"
#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_busy.h"
#include "es_rust_component.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	bool yes()
	{
		return below(2) == 0;
	}

	unsigned int color()
	{
		return static_cast<unsigned int>(generator());
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	// Rust does not take the corners of a picture away to add them again: the last digit is not always the same
	bool isNear(const Drawing& a, const Drawing& b)
	{
		const auto same = [](float one, float other)
		{ return std::abs(one - other) < 0.001f || one == other; };
		return a.kind == b.kind && a.colors == b.colors && a.numbers.size() == b.numbers.size() && std::equal(a.numbers.begin(), a.numbers.end(), b.numbers.begin(), same);
	}

	bool sameTextures(const std::vector<EsPixels>& a, const std::vector<EsPixels>& b)
	{
		const auto same = [](const EsPixels& one, const EsPixels& other)
		{ return one.width == other.width && one.height == other.height; };
		return std::equal(a.begin(), a.end(), b.begin(), b.end(), same);
	}

	const char* const TEXTS[] = {
		"",
		"WORKING...",
		"LOADING",
		"A",
		"WORKING...\r\nPlease wait",
		"LINE ONE\rLINE TWO",
		"é",
		"ÉCRAN",
		"日本語",
		"A very long message that has to be wrapped because it is wider than the fixed width of the box",
		"OPEN (A) / CLOSE (B)",
		"one\ntwo",
		"two\rthree\rfour",
		"TAB\tHERE",
		"many words that are not cut at the first line because they go on and on"
	};

	const char* text()
	{
		return TEXTS[below(static_cast<int>(std::size(TEXTS)))];
	}

	float widthOfBox()
	{
		return below(16) == 0 ? 0.0f : 40.0f + number(1600);
	}

	float heightOfBox()
	{
		return below(16) == 0 ? 0.0f : 40.0f + number(1100);
	}

	void oneBusyCase(const TestTextures& textures)
	{
		EsFont* const font = TestFonts::open(8 + below(48));
		const std::string initial = text();
		const std::string background = below(12) == 0 ? "" : (below(4) == 0 ? ":/frame.png" : TestTextures::path(below(TestTextures::SIZES), yes()));
		const unsigned int edge = color();
		const unsigned int center = color();
		const unsigned int textColor = color();
		const float corner[2] = { number(48), number(48) };

		OldBusy::Busy old(textures, font, initial, background, edge, center, corner, textColor);

		ComponentState now;
		const EsBusyLook look = { Utils::RustText::view(background), edge, center, { corner[0], corner[1] }, textColor };
		es_busy_init(now.get(), textures.now, font, Utils::RustText::view(initial), &look);

		float width = widthOfBox();
		float height = heightOfBox();
		old.setSize(width, height);
		now->place.size[0] = width;
		now->place.size[1] = height;
		now->isMoved = true;
		es_busy_fit(now.get());

		bool backgroundVisible = yes();
		es_busy_set_background(now.get(), backgroundVisible);
		std::string requested;   // empty at start, as the message of the component before any setText

		for (int count = 1 + below(5); count > 0; --count)
		{
			switch (below(6))
			{
			case 0:
			{
				const std::string next = text();
				if (next != requested)
				{
					requested = next;
					old.setTextRequested(next);
					es_busy_set_text(now.get(), Utils::RustText::view(next));
				}
				break;
			}
			case 1:
			{
				const float fixed = below(3) == 0 ? 0.0f : number(600);
				old.setFixedTextWidth(fixed);
				es_busy_set_fixed_width(now.get(), fixed);
				break;
			}
			case 2:
			{
				width = widthOfBox();
				height = heightOfBox();
				old.setSize(width, height);
				now->place.size[0] = width;
				now->place.size[1] = height;
				now->isMoved = true;
				es_busy_fit(now.get());
				break;
			}
			case 3:
			{
				const int delta = below(1200);
				old.advance(delta);
				es_widget_update(now.get(), delta);
				break;
			}
			case 4:
			{
				backgroundVisible = yes();
				es_busy_set_background(now.get(), backgroundVisible);
				break;
			}
			default:
			{
				const float fixed = below(2) == 0 ? 0.0f : width / 2.0f;
				old.setFixedTextWidth(fixed);
				es_busy_set_fixed_width(now.get(), fixed);
				const int delta = below(900);
				old.advance(delta);
				es_widget_update(now.get(), delta);
				break;
			}
			}
		}

		const Vector2f position(number(160), number(160));
		const Vector2f origin = below(3) == 0 ? Vector2f::Zero() : Vector2f(number(2), number(2));
		now->place.position[0] = position.x();
		now->place.position[1] = position.y();
		now->place.origin[0] = origin.x();
		now->place.origin[1] = origin.y();
		now->place.opacity = static_cast<unsigned char>(yes() ? 255 : 1 + below(255));
		now->ambientOpacity = static_cast<unsigned char>(yes() ? 255 : below(256));
		now->isMoved = true;
		const unsigned char opacity = es_component_seen_opacity(now.get());

		const Vector2f parent(number(160), number(160));
		WidgetRecorder before;
		WidgetRecorder after;
		before.isOnScreen = after.isOnScreen = yes();
		before.hasTexture = after.hasTexture = yes();
		old.draw(before, parent, position, origin, opacity, backgroundVisible);
		TestFonts::recorder() = &after;
		after.render(now.get(), parent.x(), parent.y());
		TestFonts::recorder() = nullptr;
		std::erase_if(after.drawings, [](const Drawing& drawing)
		    { return drawing.kind == 'c'; });

		check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear), "busy drawing");
		check(sameTextures(before.textures, after.textures), "busy pictures asked");
		check(before.bindings == after.bindings, "busy textures bound");
		es_font_close(font);
	}

	void oneAnimationCase(const TestTextures& textures)
	{
		const int count = 1 + below(4);
		std::vector<std::string> paths;
		std::vector<int> times;
		std::vector<EsAnimationFrame> frames;
		paths.reserve(count);
		times.reserve(count);
		frames.reserve(count);
		for (int i = 0; i < count; ++i)
		{
			paths.push_back(below(5) == 0 ? ":/busy_" + std::to_string(below(4)) + ".svg" : TestTextures::path(below(TestTextures::SIZES), yes()));
			times.push_back(10 + below(490));
			frames.push_back({ Utils::RustText::view(paths.back()), times.back() });
		}
		const bool loop = yes();

		OldBusy::Animation old(textures, paths, times, loop);
		ComponentState now;
		es_animated_image_init(now.get(), textures.now);
		es_animated_image_load(now.get(), { frames.data(), frames.size() }, loop);

		float width = widthOfBox();
		float height = heightOfBox();
		old.setSize(width, height);
		now->place.size[0] = width;
		now->place.size[1] = height;
		now->isMoved = true;

		for (int step = 0; step < 3; ++step)
		{
			if (step > 0)
			{
				if (below(5) == 0)
				{
					old.reset();
					es_animated_image_reset(now.get());
				}
				for (int more = 1 + below(3); more > 0; --more)
				{
					const int delta = below(800);
					old.advance(delta);
					es_widget_update(now.get(), delta);
				}
				if (below(4) == 0)
				{
					width = widthOfBox();
					height = heightOfBox();
					old.setSize(width, height);
					now->place.size[0] = width;
					now->place.size[1] = height;
					now->isMoved = true;
				}
			}

			now->place.opacity = static_cast<unsigned char>(yes() ? 255 : below(256));
			now->ambientOpacity = static_cast<unsigned char>(yes() ? 255 : below(256));
			const Vector2f parent(number(160), number(160));
			WidgetRecorder before;
			WidgetRecorder after;
			before.isOnScreen = after.isOnScreen = yes();
			before.hasTexture = after.hasTexture = yes();
			old.draw(before, parent);
			after.render(now.get(), parent.x(), parent.y());
			std::erase_if(after.drawings, [](const Drawing& drawing)
			    { return drawing.kind == 'c'; });

			check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear), "animation drawing");
			check(sameTextures(before.textures, after.textures), "animation pictures asked");
			check(before.bindings == after.bindings, "animation textures bound");
		}
	}
}   // namespace

int main()
{
	const TestTextures textures;
	for (int i = 0; i < 3000; ++i)
		oneBusyCase(textures);
	for (int i = 0; i < 1500; ++i)
		oneAnimationCase(textures);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
