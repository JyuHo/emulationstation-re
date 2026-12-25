// Compares the plans of the media cache of RomM with the ones of the C++ code that was replaced (reference/), on
// made-up libraries. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldMediaCache.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <deque>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using Utils::RustText::view;

namespace
{
	constexpr int64_t MB = 1024 * 1024;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 10)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for %s\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	int64_t below(int64_t limit)
	{
		return static_cast<int64_t>(generator() % static_cast<uint64_t>(limit));
	}

	std::string randomSetting()
	{
		const std::string settings[] = { "auto", "unlimited", "", "0", "-5", "abc", "12x", std::to_string(1 + below(300)), std::to_string(1 + below(300)), std::to_string(1 + below(2000)) };
		return settings[generator() % 10];
	}

	std::optional<EsRommDisk> randomDisk()
	{
		if (below(4) == 0)
			return std::nullopt;
		const uint64_t total = static_cast<uint64_t>(below(4000) * MB);
		return EsRommDisk{ total, static_cast<uint64_t>(below(static_cast<int64_t>(total) + 1)) };
	}

	struct Library
	{
		std::deque<std::string> names;   // the lists point to them
		std::vector<EsRommMedia> medias;
		std::vector<EsRommCachedMedia> files;
	};

	Library randomLibrary()
	{
		Library library;
		const int games = static_cast<int>(below(25));
		const int64_t largest = below(3) == 0 ? 60 * MB : 5 * MB;
		for (int game = 1; game <= games; ++game)
		{
			const bool isPinned = below(5) == 0;
			const int64_t viewed = below(2) == 0 ? 0 : below(6);
			for (int kind = 0; kind < 18; ++kind)
			{
				if (below(4) != 0)
					continue;
				const std::string& name = library.names.emplace_back(std::to_string(game) + ".png");
				if (below(5) != 0)
					library.medias.push_back({ view(name), viewed, below(3) == 0 ? 0 : below(largest), kind, game, isPinned });
				if (below(3) == 0)
					library.files.push_back({ view(name), static_cast<uint64_t>(below(largest)), kind });
			}
		}
		std::shuffle(library.medias.begin(), library.medias.end(), generator);
		return library;
	}

	void setPlan(void* out, const EsRommMediaPlan* from) noexcept
	{
		auto& plan = *static_cast<OldRomm::MediaPlan*>(out);
		plan.download.assign(from->downloads, from->downloads + from->downloadCount);
		plan.evict.assign(from->removals, from->removals + from->removalCount);
		plan.usage = from->usage;
		plan.limit = from->limit;
		plan.admit = from->full;
	}

	std::string describe(const OldRomm::MediaPlan& plan)
	{
		std::string text = std::to_string(plan.usage) + " " + std::to_string(plan.limit) + " " + std::to_string(plan.admit) + " +";
		for (const size_t place : plan.download)
			text += " " + std::to_string(place);
		text += " -";
		for (const size_t place : plan.evict)
			text += " " + std::to_string(place);
		return text;
	}

	void testPlans()
	{
		size_t downloads = 0;
		size_t removals = 0;
		for (int i = 0; i < 20000; ++i)
		{
			const Library library = randomLibrary();
			const std::string setting = randomSetting();
			const std::optional<EsRommDisk> disk = randomDisk();
			const EsRommDisk* place = disk ? &*disk : nullptr;
			const int image = static_cast<int>(below(19)) - 1;

			OldRomm::MediaPlan now;
			es_romm_media_plan({ library.medias.data(), library.medias.size() }, { library.files.data(), library.files.size() }, image, view(setting), place, &now, setPlan);
			const OldRomm::MediaPlan before = OldRomm::planMediaCache(library.medias, library.files, image, setting, place);
			CHECK(describe(now) == describe(before), setting + "\n" + describe(now) + "\n" + describe(before));
			downloads += now.download.size();
			removals += now.evict.size();
		}
		std::printf("%zu downloads, %zu removals\n", downloads, removals);
		CHECK(downloads > 100000 && removals > 100000, "the made-up libraries");
	}

	void testLimits()
	{
		for (int i = 0; i < 20000; ++i)
		{
			const std::string setting = randomSetting();
			const std::optional<EsRommDisk> disk = randomDisk();
			const EsRommDisk* place = disk ? &*disk : nullptr;
			const uint64_t usage = static_cast<uint64_t>(below(3000 * MB));
			CHECK(es_romm_media_limit(view(setting), place, usage) == OldRomm::mediaCacheLimit(setting, place, usage), setting);
		}
		for (int kind = 0; kind < 19; ++kind)
			for (int image = -1; image < 19; ++image)
				CHECK(es_romm_media_tier(kind, image) == OldRomm::mediaTier(kind, image), std::to_string(kind));
	}
}   // namespace

int main()
{
	testPlans();
	testLimits();
	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
