// Compares the supported medias and scraper name rules in Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldScraperKind.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	int failures = 0;

	void check(bool condition, const char* what, const std::string& context)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "FAILED %s for \"%s\"\n", what, context.c_str());
	}

	std::mt19937_64 generator(20270102);   // always the same data, so a failure can be reproduced

	std::string randomBytes(size_t most)
	{
		const size_t length = generator() % (most + 1);
		std::string value;
		for (size_t i = 0; i < length; ++i)
			value.push_back(static_cast<char>(generator() & 0xFF));
		return value;
	}

	void addMedia(void* out, uint8_t media) noexcept
	{
		static_cast<std::vector<int>*>(out)->push_back(media);
	}

	std::string resolve(const std::string& requested, const std::string& configured)
	{
		std::string out;
		es_scraper_resolve_name(view(requested), view(configured), &out, append);
		return out;
	}
}   // namespace

int main()
{
	// The seven scrapers of the registry (the FFI contract only passes values of the enum)
	for (int kind = 0; kind <= 6; ++kind)
	{
		std::vector<int> medias;
		es_scraper_supported_medias(static_cast<EsScraperKind>(kind), &medias, addMedia);
		const std::set<int> old = OldScraperKind::supportedMedias(kind);
		check(medias.size() == old.size() && std::equal(medias.begin(), medias.end(), old.begin()), "supportedMedias", std::to_string(kind));

		const uint32_t mask = es_scraper_media_set(static_cast<EsScraperKind>(kind));
		check(mask == OldScraperKind::mediaSet(kind), "mediaSet", std::to_string(kind));

		for (int media = -2; media <= 260; ++media)
		{
			const bool mine = es_scraper_supports_media(static_cast<EsScraperKind>(kind), static_cast<uint8_t>(media));
			const bool old = OldScraperKind::isMediaSupported(kind, media);
			if (media >= 0 && media <= 255)
				check(mine == old, "supportsMedia", std::to_string(kind) + "/" + std::to_string(media));
		}
	}

	const std::vector<std::string> values = { "", " ", "ScreenScraper", "Steam", "IGDB", std::string(1, '\0'), "\xFF\xFE" };
	for (const std::string& requested : values)
		for (const std::string& configured : values)
			check(resolve(requested, configured) == OldScraperKind::resolveName(requested, configured), "resolveName", requested + "/" + configured);

	for (int i = 0; i < 5000; ++i)
	{
		const std::string requested = i % 3 == 0 ? std::string() : randomBytes(16);
		const std::string configured = i % 4 == 0 ? std::string() : randomBytes(16);
		check(resolve(requested, configured) == OldScraperKind::resolveName(requested, configured), "resolveName", std::to_string(i));
	}

	if (failures > 0)
		std::fprintf(stderr, "%d differences\n", failures);
	else
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
