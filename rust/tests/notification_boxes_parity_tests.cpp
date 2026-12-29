// Compares the boxes of the notifications (the progress of a download and the volume), now written in Rust, with the
// C++ code they replaced (reference/OldNotificationBoxes.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldNotificationBoxes.h"

#include "ComponentState.h"
#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_component.h"
#include "es_rust_notification_widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);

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

	std::string backgroundPath()
	{
		return below(14) == 0 ? "" : (below(4) == 0 ? ":/frame.png" : TestTextures::path(below(TestTextures::SIZES), yes()));
	}

	const char* const TEXTS[] = {
		"",
		"WORKING",
		"Game name",
		"A very long message that does not fit in the small box and has to be cut with three dots",
		"é",
		"ÉCRAN",
		"日本語",
		"line one\nline two",
		"tabs\tand spaces",
		"50%"
	};

	std::string text()
	{
		return TEXTS[below(static_cast<int>(std::size(TEXTS)))];
	}

	void oneVolumeCase(const TestTextures& textures)
	{
		EsFont* const font = TestFonts::open(8 + below(40));
		const bool isSmall = yes();
		const std::string background = backgroundPath();
		const unsigned int edge = color();
		const unsigned int center = color();
		const unsigned int textColor = color();
		const unsigned int smallColor = color();
		const float corner[2] = { number(48), number(48) };
		const int level = below(5) == 0 ? 0 : (below(5) == 0 ? 100 + below(30) : below(101));

		OldNotificationBoxes::Volume old(textures, font, isSmall, background, edge, center, corner, textColor, smallColor);
		old.setLevel(level);

		ComponentState now;
		const EsVolumeInfoLook look = { Utils::RustText::view(background), edge, center, { corner[0], corner[1] }, textColor, smallColor, isSmall };
		float size[2];
		es_volume_info_init(now.get(), textures.now, font, &look, size);
		check(std::abs(size[0] - old.full.x()) < 0.001f && std::abs(size[1] - old.full.y()) < 0.001f, "volume size");
		es_volume_info_set_level(now.get(), level);

		const Vector2f position(number(120), number(120));
		const Vector2f origin = below(3) == 0 ? Vector2f::Zero() : Vector2f(number(2), number(2));
		const unsigned char opacity = static_cast<unsigned char>(below(4) == 0 ? 255 : below(256));
		now->place.size[0] = size[0];
		now->place.size[1] = size[1];
		now->place.position[0] = position.x();
		now->place.position[1] = position.y();
		now->place.origin[0] = origin.x();
		now->place.origin[1] = origin.y();
		now->place.opacity = opacity;
		now->place.scale = opacity / 255.0f;
		now->ambientOpacity = 255;
		now->isMoved = true;

		const Vector2f parent(number(120), number(120));
		WidgetRecorder before;
		WidgetRecorder after;
		before.isOnScreen = after.isOnScreen = true;
		before.hasTexture = after.hasTexture = yes();
		old.draw(before, parent, position, origin, opacity, opacity / 255.0f);
		TestFonts::recorder() = &after;
		after.render(now.get(), parent.x(), parent.y());
		TestFonts::recorder() = nullptr;
		std::erase_if(after.drawings, [](const Drawing& drawing)
		    { return drawing.kind == 'c'; });

		check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear), "volume drawing");
		check(sameTextures(before.textures, after.textures), "volume pictures asked");
		check(before.bindings == after.bindings, "volume textures bound");
		es_font_close(font);
	}

	void oneAsyncCase(const TestTextures& textures)
	{
		EsFont* const font = TestFonts::open(8 + below(40));
		const bool hasAction = yes();
		const std::string background = backgroundPath();
		const unsigned int edge = color();
		const unsigned int center = color();
		const unsigned int titleColor = color();
		const unsigned int textColor = color();
		const float corner[2] = { number(48), number(48) };

		OldNotificationBoxes::Async old(textures, font, hasAction, background, edge, center, corner, titleColor, textColor);

		ComponentState now;
		const EsAsyncNotificationLook look = { Utils::RustText::view(background), edge, center, { corner[0], corner[1] }, titleColor, textColor };
		float size[2];
		es_async_notification_init(now.get(), textures.now, font, &look, hasAction, size);
		check(std::abs(size[0] - old.full.x()) < 0.001f && std::abs(size[1] - old.full.y()) < 0.001f, "async size");

		const Vector2f position(number(160), number(160));
		const Vector2f origin = below(3) == 0 ? Vector2f::Zero() : Vector2f(number(2), number(2));
		now->place.size[0] = size[0];
		now->place.size[1] = size[1];
		now->place.position[0] = position.x();
		now->place.position[1] = position.y();
		now->place.origin[0] = origin.x();
		now->place.origin[1] = origin.y();

		for (int frame = 0, count = 1 + below(3); frame < count; ++frame)
		{
			const std::string title = text();
			const std::string game = text();
			const std::string action = text();
			const int percent = below(5) == 0 ? -below(10) : (below(6) == 0 ? 100 + below(50) : below(101));
			old.pendingTitle = title;
			old.pendingGame = game;
			old.pendingAction = action;
			old.percent = percent;
			es_async_notification_set_texts(now.get(), Utils::RustText::view(title), Utils::RustText::view(game), Utils::RustText::view(action));
			es_async_notification_set_percent(now.get(), percent);

			now->place.opacity = static_cast<unsigned char>(yes() ? 255 : 1 + below(254));
			now->ambientOpacity = static_cast<unsigned char>(yes() ? 255 : below(256));
			now->isMoved = true;
			const unsigned char opacity = es_component_seen_opacity(now.get());

			const Vector2f parent(number(140), number(140));
			WidgetRecorder before;
			WidgetRecorder after;
			before.isOnScreen = after.isOnScreen = true;
			before.hasTexture = after.hasTexture = yes();
			old.draw(before, parent, position, origin, opacity);
			TestFonts::recorder() = &after;
			after.render(now.get(), parent.x(), parent.y());
			TestFonts::recorder() = nullptr;
			std::erase_if(after.drawings, [](const Drawing& drawing)
			    { return drawing.kind == 'c'; });

			check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear), "async drawing");
			check(sameTextures(before.textures, after.textures), "async pictures asked");
			check(before.bindings == after.bindings, "async textures bound");
		}
		es_font_close(font);
	}
}   // namespace

int main()
{
	const TestTextures textures;
	for (int i = 0; i < 1500; ++i)
		oneVolumeCase(textures);
	for (int i = 0; i < 1500; ++i)
		oneAsyncCase(textures);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
