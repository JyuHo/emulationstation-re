// Compares the bar of the lists, that is a component written in Rust, with the C++ class it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldScrollbar.h"

#include "ComponentState.h"
#include "es_rust_widget.h"
#include "utils/RustText.h"

#include <cstdio>
#include <random>

namespace
{
	using OldScrollbar::Drawing;

	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// A renderer that writes down what it is asked
	struct Recorder
	{
		int width;
		int height;
		bool isOnScreen;
		std::vector<Drawing> drawings;
		float seen[2] = {};

		static Recorder& of(void* context)
		{
			return *static_cast<Recorder*>(context);
		}

		EsCanvas canvas()
		{
			return { this,
				[](void* context, float* out)
				{ out[0] = static_cast<float>(of(context).width); out[1] = static_cast<float>(of(context).height); },
				[](void* context, const float*, const float* size)
				{ of(context).seen[0] = size[0]; of(context).seen[1] = size[1]; return of(context).isOnScreen; },
				[](void* context, const float* matrix)
				{ of(context).drawings.push_back({ 'm', { matrix[12], matrix[13] }, 0 }); },
				[](void* context, const float* area, uint32_t color)
				{ of(context).drawings.push_back({ 'r', { area, area + 4 }, color }); },
				[](void* context, const float* area, float radius, uint32_t color)
				{ of(context).drawings.push_back({ 'o', { area[0], area[1], area[2], area[3], radius }, color }); } };
		}
	};

	std::string side()
	{
		static const char* const WORDS[] = { "left", "top", "reversed", "outer", "inner", "right", "bottom", "le", "ft", " " };
		std::string text;
		for (int count = below(4); count > 0; --count)
			text += WORDS[below(10)];
		return text;
	}

	void dress(OldScrollbar::Bar& old, EsComponent* bar)
	{
		old.mEnabled = below(8) != 0;
		es_scrollbar_enable(bar, old.mEnabled);
		old.mColor = below(8) == 0 ? 0 : generator();
		es_scrollbar_set_color(bar, old.mColor);
		if (below(4) != 0)
			es_scrollbar_set_thickness(bar, old.mScrollSize = static_cast<float>(below(300)) / 10000.0f);
		if (below(4) != 0)
			es_scrollbar_set_corner(bar, old.mCornerSize = static_cast<float>(below(6)) / 2.0f);
		const std::string text = side();
		old.mAlignment = OldWidgets::side(text);
		es_scrollbar_set_side(bar, Utils::RustText::view(text));
	}

	void draw(const OldScrollbar::Bar& old, EsComponent* bar, int width, int height)
	{
		const Vector2f parent(static_cast<float>(below(200)), static_cast<float>(below(200)));
		const float place[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, parent.x(), parent.y(), 0, 1 };
		Recorder recorder{ width, height, below(8) != 0, {} };
		const EsCanvas canvas = recorder.canvas();
		es_widget_render(bar, place, &canvas);
		const auto drawings = old.render(parent, width, height, recorder.isOnScreen);
		check(drawings == recorder.drawings, "drawing of a bar: " + std::to_string(drawings.size()) + " " + std::to_string(recorder.drawings.size()));
		check(recorder.drawings.empty() || Vector2f(recorder.seen[0], recorder.seen[1]) == old.mSize, "size on the screen");
	}

	void bars()
	{
		OldScrollbar::Bar old;
		ComponentState now;
		EsComponent* bar = now.get();
		es_scrollbar_init(bar);
		check(!es_scrollbar_is_enabled(bar), "a new bar");
		dress(old, bar);
		check(es_scrollbar_is_enabled(bar) == old.mEnabled, "enabled");

		const int width = 320 + below(3500);
		const int height = 240 + below(2000);
		const float screen[2] = { static_cast<float>(width), static_cast<float>(height) };
		for (int i = 0; i < 40; ++i)
		{
			switch (below(6))
			{
			case 0:
			{
				const float list[4] = { number(500), number(500), number(1900), number(1000) };
				const bool isVertical = below(3) != 0;
				old.setContainerBounds(Vector2f(list[0], list[1]), Vector2f(list[2], list[3]), width, height, isVertical);
				es_scrollbar_follow(bar, list, screen, isVertical);
				break;
			}
			case 1:
				old.mMax = below(8) == 0 ? 0.0f : number(9000);
				old.mPage = number(2000);
				es_scrollbar_set_range(bar, 0, old.mMax, old.mPage);
				break;
			case 2:
			{
				const float position = below(3) == 0 ? old.mPosition : number(static_cast<int>(old.mMax) + 1);
				old.setScrollPosition(position);
				es_scrollbar_set_position(bar, position);
				break;
			}
			case 3:
				if (below(3) == 0)
				{
					old.onCursorChanged();
					es_scrollbar_show(bar);
				}
				else if (below(4) == 0)
				{
					// Its time stops
					old.mEnabled = !old.mEnabled;
					es_scrollbar_enable(bar, old.mEnabled);
				}
				break;
			default:
			{
				const int elapsed = below(4) == 0 ? below(2000) : below(200);
				old.update(elapsed);
				es_widget_update(bar, elapsed);
			}
			}
			check(old.mVisible == bar->place.isVisible, "visible");
			check(old.mSize == Vector2f(bar->place.size[0], bar->place.size[1]) && old.mCorner == Vector2f(bar->place.position[0], bar->place.position[1]), "place of a bar");
			draw(old, bar, width, height);
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 50000; ++i)
		bars();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
