// Compares the help bar, now a component written in Rust, with the C++ HelpComponent it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldHelp.h"

#include "ComponentState.h"
#include "TestFonts.h"
#include "TestTextures.h"
#include "WidgetRecorder.h"
#include "es_rust_help.h"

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

	std::vector<OldHelp::Prompt> prompts()
	{
		static const char* const TEXTS[] = {
			"", "A", "SELECT", "SAVE / STATES", "SAVE (HOLD)", "BACK", "CHANGE", "SEARCH / FILTER",
			"é", "ÉCRAN", "日本語", "RECHERCHER / ALÉATOIRE", "A very long help prompt that has to be cut somewhere / with details",
			"OPEN (A) / CLOSE (B)"};
		std::vector<OldHelp::Prompt> list;
		for (int count = below(7); count > 0; --count)
		{
			const std::string icon = below(4) == 0 ? "" : TestTextures::path(below(TestTextures::SIZES), yes());
			list.push_back({ icon, TEXTS[below(static_cast<int>(std::size(TEXTS)))] });
		}
		return list;
	}

	void oneCase(const TestTextures& textures)
	{
		OldHelp::Setup setup;
		setup.screen[0] = 320.0f + number(2200);
		setup.screen[1] = 180.0f + number(1000);
		setup.iconColor = color();
		setup.textColor = color();
		setup.glowColor = color();
		setup.glowSize = yes() ? static_cast<unsigned int>(1 + below(7)) : 0;
		setup.glowOffset = Vector2f(number(9) - 4, number(9) - 4);
		setup.position = Vector2f(number(120), number(120));
		setup.origin = Vector2f(number(2), number(2));
		if (below(4) == 0)
			setup.origin = Vector2f::Zero();
		setup.isRtl = yes();
		setup.show = below(9) != 0;
		setup.drawClock = yes();
		setup.clock12 = yes();

		const std::vector<OldHelp::Prompt> list = prompts();
		EsFont* const font = TestFonts::open(8 + below(48));
		OldHelp::Help old(textures, font, setup, list);

		ComponentState now;
		es_help_init(now.get(), textures.now);
		const EsHelpSetup given = {
			{ setup.screen[0], setup.screen[1] },
			setup.iconColor,
			setup.textColor,
			setup.glowColor,
			setup.glowSize,
			{ setup.glowOffset.x(), setup.glowOffset.y() },
			setup.isRtl,
			setup.show,
			setup.drawClock,
			setup.clock12,
		};
		std::vector<EsHelpItem> items;
		items.reserve(list.size());
		for (const OldHelp::Prompt& prompt : list)
			items.push_back({ Utils::RustText::view(prompt.icon), Utils::RustText::view(prompt.text) });
		const EsHelpSize size = es_help_set(now.get(), font, &given, { items.data(), items.size() });

		check(size.isActive == old.mActive, "active");
		check(size.width == old.mWidth && size.height == old.mHeight, "size");
		check(size.shown == old.mColumns.size(), "shown prompts");
		if (!old.mActive)
		{
			es_font_close(font);
			return;
		}

		for (size_t i = 0; i < old.mColumns.size() * 4; ++i)
			check(std::abs(es_help_column_width(now.get(), static_cast<size_t>(i)) - old.mColumnWidths[i]) < 0.001f, "column width");
		for (size_t i = 0; i < old.mColumns.size(); ++i)
		{
			float width = 0.0f;
			for (size_t part = 0; part < 4; ++part)
				width += old.mColumnWidths[i * 4 + part];
			check(std::abs(es_help_item_width(now.get(), i) - width) < 0.001f, "item width");
		}

		now->place.position[0] = setup.position.x();
		now->place.position[1] = setup.position.y();
		now->place.origin[0] = setup.origin.x();
		now->place.origin[1] = setup.origin.y();
		now->place.size[0] = size.width;
		now->place.size[1] = size.height;
		now->place.opacity = static_cast<unsigned char>(yes() ? 255 : 1 + below(255));
		now->ambientOpacity = 255;
		now->isMoved = true;

		const Vector2f parent(number(160), number(160));
		WidgetRecorder before;
		WidgetRecorder after;
		before.isOnScreen = after.isOnScreen = yes();
		before.hasTexture = after.hasTexture = yes();
		old.draw(before, parent, now->place.opacity);
		TestFonts::recorder() = &after;
		after.render(now.get(), parent.x(), parent.y());
		TestFonts::recorder() = nullptr;
		std::erase_if(after.drawings, [](const Drawing& drawing)
		    { return drawing.kind == 'c'; });

		check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear), "drawing");
		const auto sameTexture = [](const EsPixels& a, const EsPixels& b)
		{ return a.width == b.width && a.height == b.height; };
		check(std::equal(before.textures.begin(), before.textures.end(), after.textures.begin(), after.textures.end(), sameTexture), "pictures asked");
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
