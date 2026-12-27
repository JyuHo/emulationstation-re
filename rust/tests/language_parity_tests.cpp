// Compares the languages and the regions of games found in Rust with the C++ code of LangInfo they replaced
// (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/LangParser.h"
#include "utils/RustText.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>
#include <unordered_set>

namespace
{
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	// The words that tell something, and some that do not. Not "india": the old code had it with another letter
	std::string randomWord()
	{
		return pick({ "usa", "us", "u", "europe", "eu", "e", "ue", "euro", "w", "wor", "world", "uk", "gb", "es", "spain", "s", "fr", "france", "fre", "french", "f", "de", "germany", "d", "it", "italy", "i", "nl", "netherlands", "gr", "greece", "no", "sw", "sweden", "se", "pt", "portugal", "pl", "poland", "en", "jp", "japan", "ja", "j", "br", "brazil", "ru", "r", "kr", "korea", "k", "cn", "china", "hong", "kong", "ch", "hk", "as", "tw", "canada", "ca", "c", "fc", "in",
		    "", "v1.1", "beta", "1", "rev", "!", "t", "\xC3\xA9", "\xFF", "disc" });
	}

	std::string randomName()
	{
		std::string name = pick({ "", "game", "a b", "gamej" });
		for (size_t groups = generator() % 5; groups > 0; --groups)
		{
			const size_t kind = generator() % 8;
			name += std::string(" ") + (kind < 4 ? "(" : kind < 6 ? "[" : "_");
			for (size_t words = 1 + generator() % 4; words > 0; --words)
				name += pick({ "", "", "", "", "t-", "t+", "t-t+" }) + randomWord() + (words > 1 ? pick({ ",", ", ", " ", "_", "-" }) : "");
			name += generator() % 20 == 0 ? "" : (kind < 4 ? ")" : kind < 6 ? "]" : "_");
		}
		return name + pick({ ".zip", ".zip", "j.zip", ".nes", "" });
	}

	std::string randomLocale()
	{
		return pick({ "", "fr_FR", "en_US", "en_GB", "pt_BR", "pt_PT", "ja_JP", "de_DE", "es_ES", "zh_CN", "zh_TW", "fr_CA", "ko_KR", "it_IT", "sv_SE", "fr", "en", "jp_JP", "FR_fr", "nl_NL" });
	}

	void testNames()
	{
		for (int i = 0; i < 100000; ++i)
		{
			const std::string name = randomName();
			const std::string system = pick({ "", "nes", "mame", "thomson", "pc88", "pc98", "pcfx", "wswan", "wswanc", "x68000", "sg1000", "snes" });
			const std::string locale = randomLocale();
			const bool isArcade = system == "mame";

			Reference::sLocale = locale;
			const Reference::LangInfo old = Reference::LangInfo::parse(name, system, isArcade);
			std::string region;
			std::unordered_set<std::string> languages;
			es_language_parse(view(name), view(system), isArcade, view(locale), &region, Utils::RustText::append, &languages, [](void* out, const uint8_t* data, size_t length)
			    { static_cast<std::unordered_set<std::string>*>(out)->emplace(reinterpret_cast<const char*>(data), length); });
			CHECK(region == old.region, name + " / " + system + " / " + locale + ": " + region + ", " + old.region);
			CHECK(languages == old.languages, name + " / " + system);
		}
	}

	void testFlags()
	{
		for (int i = 0; i < 100000; ++i)
		{
			std::string languages;
			for (size_t count = generator() % 4; count > 0; --count)
				languages += pick({ "en", "en", "fr", "de", "jp", "br", "cn", "", "pt" }) + (count > 1 ? "," : "");

			const std::string region = pick({ "", "", "eu", "us", "jp", "wr", "br", "cn", "x" });
			Reference::sLocale = randomLocale();
			std::string flag;
			es_language_flag(view(languages), view(region), view(Reference::sLocale), &flag, Utils::RustText::append);
			const std::string old = Reference::LangInfo::getFlag(languages, region);
			CHECK(flag == old, languages + " / " + region + " / " + Reference::sLocale + ": " + flag + ", " + old);
		}
	}
}

int main()
{
	testNames();
	testFlags();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
