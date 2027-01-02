// Compares the runtime key formatting rules in Rust with the C++ code they replaced (reference/), on hostile inputs.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/OldScraperKeyFormat.h"
#include "utils/RustText.h"

#include <cstdio>
#include <random>
#include <string>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::string context;

	std::string escape(const std::string& value)
	{
		std::string out;
		static const char* digits = "0123456789ABCDEF";
		for (unsigned char c : value)
		{
			if (c >= 0x20 && c < 0x7F && c != '\\')
			{
				out.push_back(static_cast<char>(c));
				continue;
			}
			out += "\\x";
			out.push_back(digits[c >> 4]);
			out.push_back(digits[c & 15]);
		}
		return out;
	}

	void check(const std::string& mine, const std::string& old, const char* what)
	{
		if (mine != old && ++failures <= 10)
			std::fprintf(stderr, "FAILED %s for \"%s\": Rust \"%s\" != C++ \"%s\"\n", what, escape(context).c_str(), escape(mine).c_str(), escape(old).c_str());
	}

	std::mt19937_64 generator(20270102);   // always the same data, so a failure can be reproduced

	std::string randomBytes(size_t most)
	{
		static const unsigned char hostile[] = { 0, 1, '\n', '\r', ' ', '%', '+', ':', '&', '=', '?', '/', '\\', '#', 0xC3, 0xA9, 0xFF, 0xFE, 0x7F, 0x80, 0 };
		static const size_t hostileCount = sizeof(hostile) / sizeof(hostile[0]);
		const size_t length = generator() % (most + 1);
		std::string value;
		value.reserve(length);
		for (size_t i = 0; i < length; ++i)
		{
			if (generator() % 3 == 0)
				value.push_back(static_cast<char>(hostile[generator() % hostileCount]));
			else
				value.push_back(static_cast<char>(generator() & 0xFF));
		}
		return value;
	}

	std::string encode(const std::string& value)
	{
		std::string out;
		es_scraper_url_encode(view(value), &out, append);
		return out;
	}

	std::string screenLogin(const std::string& id, const std::string& password, const std::string& compiled)
	{
		std::string out;
		es_scraper_screenscraper_login(view(id), view(password), view(compiled), &out, append);
		return out;
	}

	std::string gamesKey(const std::string& userKey, const std::string& compiled)
	{
		std::string out;
		es_scraper_gamesdb_key(view(userKey), view(compiled), &out, append);
		return out;
	}

	std::string hfsLogin(const std::string& user, const std::string& password, const std::string& compiled)
	{
		std::string out;
		es_scraper_hfs_login(view(user), view(password), view(compiled), &out, append);
		return out;
	}

	std::string cheevos(const std::string& user, const std::string& webAPIKey, const std::string& compiled)
	{
		std::string out;
		es_scraper_cheevos_login(view(user), view(webAPIKey), view(compiled), &out, append);
		return out;
	}

	void compare(const std::string& value, const std::string& a, const std::string& b)
	{
		context = "urlEncode(" + value + ")";
		check(encode(value), OldScraperKeyFormat::urlEncode(value), "urlEncode");
		context = "screenScraperDevLogin(" + value + "," + a + "," + b + ")";
		check(screenLogin(value, a, b), OldScraperKeyFormat::screenScraperDevLogin(value, a, b), "screenScraperDevLogin");
		context = "screenScraperDevLogin(" + a + "," + value + "," + b + ")";
		check(screenLogin(a, value, b), OldScraperKeyFormat::screenScraperDevLogin(a, value, b), "screenScraperDevLogin password");
		context = "gamesDBAPIKey(" + value + "," + b + ")";
		check(gamesKey(value, b), OldScraperKeyFormat::gamesDBAPIKey(value, b), "gamesDBAPIKey");
		context = "hfsDBLogin(" + value + "," + a + "," + b + ")";
		check(hfsLogin(value, a, b), OldScraperKeyFormat::hfsDBLogin(value, a, b), "hfsDBLogin");
		context = "hfsDBLogin(" + a + "," + value + "," + b + ")";
		check(hfsLogin(a, value, b), OldScraperKeyFormat::hfsDBLogin(a, value, b), "hfsDBLogin password");
		context = "cheevosLogin(" + value + "," + a + "," + b + ")";
		check(cheevos(value, a, b), OldScraperKeyFormat::cheevosLogin(value, a, b), "cheevosLogin");
		context = "cheevosLogin(" + a + "," + value + "," + b + ")";
		check(cheevos(a, value, b), OldScraperKeyFormat::cheevosLogin(a, value, b), "cheevosLogin key");
	}
}   // namespace

int main()
{
	const std::vector<std::string> fixed = {
		"", " ", "a", "AZaz09-_.~", "a b+c", "a%20b", "a/b?c=d&e", "colon:here", "\\", "\xC3\xA9", "\xFF\xFE",
		std::string("\0", 1), std::string("a\0b", 3)
	};
	for (size_t i = 0; i < fixed.size(); ++i)
		for (size_t j = 0; j < fixed.size(); ++j)
			compare(fixed[i], fixed[(i + j) % fixed.size()], fixed[(j + i * 3) % fixed.size()]);

	// Very long texts, once each
	const std::string longText = std::string(300000, '\xFF');
	compare(longText, "a", "b");
	compare("a", longText, "b");

	for (int i = 0; i < 4000; ++i)
	{
		const std::string value = randomBytes(i % 200 == 0 ? 2048 : 48);
		const std::string a = randomBytes(8);
		const std::string b = randomBytes(8);
		compare(value, a, b);
	}

	if (failures > 0)
		std::fprintf(stderr, "%d differences\n", failures);
	else
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
