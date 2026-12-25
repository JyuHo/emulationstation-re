// Compares the moves of the view of the systems of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldSystemView.h"

#include "es_rust.h"

#include "utils/RustTexts.h"

#include <cstdio>
#include <random>

using Utils::RustText::view;
using Utils::RustText::views;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void moves()
	{
		static const char* const STYLES[] = { "auto", "fade", "fade & slide", "slide", "instant", "", "Fade" };
		const std::string chosen = STYLES[below(7)];
		const std::string byTheme = STYLES[below(7)];
		const std::string style = OldSystemView::transition(chosen, byTheme);

		const int count = 1 + below(12);
		const float from = static_cast<float>(below(count * 9)) / 9.0f;
		const float to = es_carousel_nearest(from, static_cast<float>(below(count)), static_cast<float>(count));
		const bool movesCarousel = below(2) == 0;
		const float time = static_cast<float>(below(1101)) / 1000.0f;
		const EsSystemsMove move = { from, to, static_cast<float>(count), es_systems_transition(view(chosen), view(byTheme)), movesCarousel };

		OldSystemView::View old;
		const float duration = old.move(style, from, to, static_cast<float>(count), movesCarousel, time, 400.0f);
		const EsSystemsPlace place = es_systems_place(&move, time);
		check(place.carousel == old.mCamOffset, "place of the carousel");
		check(place.extras == old.mExtrasCamOffset, "place of the extras");
		check(place.fade == old.mExtrasFadeOpacity && place.shift == old.mExtrasFadeMove, "fade of the extras");
		check(es_systems_duration(&move, 400.0f) == duration, "time of a move");

		const int cursor = below(count + 2) - 1;
		const int fading = below(count + 2) - 1;
		check(es_systems_shift(fading, cursor, count, place.shift) == OldSystemView::shift(fading, cursor, count, old.mExtrasFadeMove), "shift of the extras");

		int32_t systems[5];
		bool isNext[5];
		const size_t shown = es_systems_visible(place.extras, cursor, fading, count, systems);
		check(std::vector<int>(systems, systems + shown) == OldSystemView::visible(place.extras, cursor, fading, count), "systems to update");
		es_systems_neighbours(cursor, count, systems, isNext);
		const auto neighbours = OldSystemView::neighbours(cursor, count);
		for (int i = 0; i < 5; ++i)
			check(neighbours[i] == std::pair<int, bool>(systems[i], isNext[i]), "systems to load");

		std::vector<std::string> groups;
		const int kinds = 1 + below(4);
		while (static_cast<int>(groups.size()) < count)
			groups.insert(groups.end(), 1 + below(3), std::string(1, static_cast<char>('a' + below(kinds))));
		groups.resize(count);
		const auto labels = views(groups);
		for (int system = 0; system < count; ++system)
			for (const bool isForward : { true, false })
				check(static_cast<int>(es_systems_to_group({ labels.data(), labels.size() }, system, isForward)) == OldSystemView::toGroup(groups, system, isForward), "next group");
	}
}   // namespace

int main()
{
	int32_t systems[4];
	check(es_systems_visible(0.0f, -1, -1, 0, systems) == 0, "no system");

	for (int i = 0; i < 300000; ++i)
		moves();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
