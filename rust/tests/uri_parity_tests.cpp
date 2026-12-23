// Compares the web addresses of Utils::Uri in Rust with the C++ code it replaced (reference/). Built with
// -DES_TESTS=ON, run with ctest.

#include "reference/Uri.h"
#include "utils/Uri.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <string>

namespace
{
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

	std::string randomKey()
	{
		return pick({ "media", "maxwidth", "maxheight", "jeuid", "", "a", "MEDIA" });
	}

	std::string randomValue()
	{
		return pick({ "", "1", "box-2D(eu)", "http://a/b?c", "a=b", "\xC3\xA9", "\xFF", "%20", "x y", "#x" });
	}

	std::string randomUrl()
	{
		std::string url = pick({ "https://", "http://", "ftp://" }) + pick({ "www.screenscraper.fr", "a:80", "me:x@a.fr" }) + "/";
		url += pick({ "", "image.php", "api2/mediaJeu.php", "a//b/", "a:b", "a&b=c" });
		for (size_t count = generator() % 6, i = 0; i < count; ++i)
			url += (i == 0 ? "?" : "&") + (generator() % 6 ? randomKey() + "=" + randomValue() : pick({ "", "flag" }));

		return url;
	}

	void testUrls()
	{
		for (int i = 0; i < 50000; ++i)
		{
			const std::string url = randomUrl();
			Utils::Uri uri(url);
			Reference::Uri old(url);
			for (int j = 0; j < 3; ++j)
			{
				const std::string key = randomKey();
				const std::string value = randomValue();
				CHECK(uri.argument(key) == old.arguments[key], url);
				uri.setArgument(key, value);
				old.arguments.set(key, value);
				CHECK(uri.toString() == old.toString(), url);
			}
		}
	}

	// The old code gave wrong addresses for these
	void testFixes()
	{
		Utils::Uri noPath("https://a.fr?x=1");
		noPath.setArgument("y", "2");
		CHECK(noPath.toString() == "https://a.fr/?x=1&y=2", noPath.toString());

		Utils::Uri noProtocol("a.fr/b.png");
		noProtocol.setArgument("y", "2");
		CHECK(noProtocol.toString() == "a.fr/b.png?y=2", noProtocol.toString());
	}
}

int main()
{
	testUrls();
	testFixes();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
