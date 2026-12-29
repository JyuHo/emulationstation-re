// Compares the status strip, now drawn in Rust, with the C++ ControllerActivityComponent and BatteryIndicatorComponent
// it replaced (reference/OldControllerActivity.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldControllerActivity.h"

#include "ComponentState.h"
#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_activity.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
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
		"75% ",
		"100% ",
		"0% ",
		"50%",
		"25%",
		"A",
		"é",
		"ÉCRAN",
		"日本語",
		"127% ",
		"VERY LONG BATTERY TEXT THAT HAS TO BE WRAPPED IN THE BAR",
		"50%\nline",
	};

	struct TestItem
	{
		std::unique_ptr<TestTexture> texture;
		OldControllerActivity::Item old;
		bool hasPicture = false;
		bool hasText = false;
		std::string text;
		unsigned int color = 0;
		int shape = 0;
	};

	void oneCase(const TestTextures& textures)
	{
		OldControllerActivity::Strip old;
		old.spacing = number(16);
		old.side = below(3);
		old.colorShift = color();
		old.debugImage = below(8) == 0;

		float width = 20.0f + number(1800);
		float height = 5.0f + number(100);
		float spacing = old.spacing;
		int side = old.side;
		bool debugImage = old.debugImage;

		const int count = below(6);
		std::vector<TestItem> items;
		items.reserve(count);
		bool anyText = false;
		for (int i = 0; i < count; ++i)
		{
			TestItem item;
			if (below(5) != 0)
			{
				item.hasPicture = true;
				item.texture = std::make_unique<TestTexture>(textures, below(TestTextures::SIZES), yes(), false);
				item.old.picture = item.texture->old;
			}
			item.shape = below(3);
			item.color = color();
			item.hasText = below(5) != 0;
			if (item.hasText)
			{
				item.text = TEXTS[below(static_cast<int>(std::size(TEXTS)))];
				anyText = true;
			}
			item.old.color = item.color;
			item.old.shape = item.shape;
			item.old.hasText = item.hasText;
			item.old.text = item.text;
			items.push_back(std::move(item));
		}

		EsFont* const font = anyText ? TestFonts::open(4 + below(60)) : nullptr;
		old.font = font;

		ComponentState now;
		es_activity_init(now.get());

		// The old component keeps its text caches when its place or its size changes: as onSizeChanged cleared them,
		// clear them here too when the size changes.
		float lastWidth = width;
		float lastHeight = height;

		const float parentX = number(120);
		const float parentY = number(120);
		float positionX = number(300);
		float positionY = number(300);
		float originX = below(3) == 0 ? 0.0f : number(2);
		float originY = below(3) == 0 ? 0.0f : number(2);
		bool isVisible = below(12) != 0;
		const unsigned char opacity = static_cast<unsigned char>(yes() ? 255 : 1 + below(255));
		bool hasTexture = yes();
		bool isOnScreen = below(10) != 0;

		for (int frame = 0, frames = 1 + below(2); frame < frames; ++frame)
		{
			if (frame > 0)
			{
				switch (below(7))
				{
				case 0:
				{
					if (!items.empty())
					{
						TestItem& item = items[below(static_cast<int>(items.size()))];
						item.color = color();
						item.old.color = item.color;
					}
					break;
				}
				case 1:
				{
					if (!items.empty())
					{
						TestItem& item = items[below(static_cast<int>(items.size()))];
						if (item.hasText)
						{
							item.text = TEXTS[below(static_cast<int>(std::size(TEXTS)))];
							item.old.text = item.text;
						}
					}
					break;
				}
				case 2:
				{
					width = 20.0f + number(1800);
					height = 5.0f + number(100);
					break;
				}
				case 3:
				{
					spacing = number(16);
					old.spacing = spacing;
					break;
				}
				case 4:
				{
					side = below(3);
					old.side = side;
					break;
				}
				case 5:
				{
					positionX = number(300);
					positionY = number(300);
					originX = below(3) == 0 ? 0.0f : number(2);
					originY = below(3) == 0 ? 0.0f : number(2);
					break;
				}
				default:
				{
					debugImage = !debugImage;
					old.debugImage = debugImage;
					hasTexture = yes();
					isVisible = below(12) != 0;
					break;
				}
				}
			}

			if (width != lastWidth || height != lastHeight)
			{
				old.clearCaches();
				lastWidth = width;
				lastHeight = height;
			}

			std::vector<OldControllerActivity::Item> oldItems;
			std::vector<EsActivityItem> newItems;
			oldItems.reserve(items.size());
			newItems.reserve(items.size());
			for (const TestItem& item : items)
			{
				oldItems.push_back(item.old);
				newItems.push_back({ item.hasPicture ? item.texture->now : nullptr, item.color, static_cast<uint8_t>(item.shape), Utils::RustText::view(item.text) });
			}
			// The empty strings of the items without texts live until `es_activity_set` returns.
			const EsActivitySetup setup = { spacing, old.colorShift, static_cast<uint8_t>(side), debugImage };
			es_activity_set(now.get(), font, &setup, { newItems.data(), newItems.size() });

			now->place.size[0] = width;
			now->place.size[1] = height;
			now->place.position[0] = positionX;
			now->place.position[1] = positionY;
			now->place.origin[0] = originX;
			now->place.origin[1] = originY;
			now->place.scale = 1.0f;
			now->place.opacity = opacity;
			now->place.isVisible = isVisible;
			now->ambientOpacity = 255;
			now->isMoved = true;

			WidgetRecorder before;
			WidgetRecorder after;
			before.isOnScreen = after.isOnScreen = isOnScreen;
			before.hasTexture = after.hasTexture = hasTexture;

			TestFonts::recorder() = &before;
			old.draw(before, parentX, parentY, positionX, positionY, originX, originY, width, height, isVisible, oldItems);
			TestFonts::recorder() = &after;
			after.render(now.get(), parentX, parentY);
			TestFonts::recorder() = nullptr;
			std::erase_if(after.drawings, [](const Drawing& drawing)
			    { return drawing.kind == 'c'; });

			check(before.drawings.size() == after.drawings.size(), "drawing count");
			check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear), "drawing");
			check(sameTextures(before.textures, after.textures), "pictures asked");
			check(before.bindings == after.bindings, "textures bound");
		}

		if (font != nullptr)
			es_font_close(font);
	}
}   // namespace

int main()
{
	const TestTextures textures;
	for (int i = 0; i < 3000; ++i)
		oneCase(textures);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
