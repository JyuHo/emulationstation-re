// Compares the list of the themes and what GitHub tells of a repository with the old code (reference/OldDownloads.h), on
// made-up answers. Built with -DES_TESTS=ON, run with ctest.

#include "FakeWeb.h"
#include "reference/OldDownloads.h"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <random>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& what)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, what.c_str());
	}

#define CHECK(x, what) check((x), #x, __LINE__, (what))

	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	// Sometimes missing
	std::string field(const char* name, const std::string& value)
	{
		return generator() % 8 == 0 ? "" : std::string("\"") + name + "\": " + value + ", ";
	}

	std::string randomTheme()
	{
		if (generator() % 12 == 0)
			return pick({ "null", "5", "[]", "\"x\"", "{}" });
		return "{" + field("theme", pick({ "\"art-book\"", "\"é\"", "\"\"", "12", "1.5", "null" })) +
		       field("theme_url", pick({ "\"https://github.com/a/es-theme\"", "\"x\"", "false" })) +
		       field("author", pick({ "\"me\"", "7", "[]" })) + field("last_update", pick({ "\"2026-12-01\"", "20261201" })) +
		       field("up_to_date", pick({ "1", "\"1\"", "\"x\"", "true", "-3" })) +
		       field("size", pick({ "12", "\"34\"", "\" 5 MB\"", "1.5", "99999999999", "\"99999999999\"", "null" })) +
		       field("screenshot", pick({ "\"a.png\"", "\"img/b.png\"", "\"https://x/c.png\"", "\"http://x/d.png\"", "\"httpx\"", "\"\"", "4" })) + "\"end\": 0}";
	}

	size_t compareThemes()
	{
		std::string json;
		for (size_t count = generator() % 5; count > 0; --count)
			json += (json.empty() ? "" : ",") + randomTheme();
		json = "{\"data\": [" + json + "]}";
		if (generator() % 20 == 0)
			json.erase(generator() % json.size(), 1);

		const std::string address = pick({ "https://a.org/list/themes.json", "https://a.org/themes.json", "themes.json", "", "https://a.org//x/" });
		std::vector<old_downloads::Theme> themes;
		const auto add = [](void* out, const EsThemeOfList* theme) noexcept
		{ static_cast<std::vector<old_downloads::Theme>*>(out)->push_back({ text(theme->name), text(theme->address), text(theme->author), text(theme->date), text(theme->image), theme->upToDate, theme->size }); };
		es_theme_list(view(json), view(address), &themes, add);
		CHECK(themes == old_downloads::themes(json, address), address + " " + json);
		return themes.size();
	}

	// As GitHub writes it for ES
	std::string randomRepository()
	{
		return "{\n  \"id\": 5,\n  \"size\": " + pick({ "0", "12", "34567", "9999999" }) + ",\n  \"default_branch\": \"" + pick({ "main", "master", "v2.0", "feature/x" }) +
		       "\",\n  \"parent\": {\n    \"size\": 7,\n    \"default_branch\": \"other\",\n    \"id\": 1\n  }\n}";
	}

	void compareRepository()
	{
		FakeWeb requests;
		const std::string address = "https://github.com/a/theme";
		const bool isKnown = generator() % 6 != 0;
		const std::string json = isKnown ? randomRepository() : "";
		if (isKnown)
			requests.answers["https://api.github.com/repos/a/theme"] = json;

		std::string branch;
		const EsWeb web = requests.web();
		es_repository_branch(&web, view(address), &branch, append);
		CHECK(branch == old_downloads::defaultBranch(json), json);

		// A part of the file is there: the percentage tells the size that ES knows
		const int64_t size = old_downloads::size(json);
		requests.moves = { { -1, 3000 } };
		requests.answers[address + "/archive/" + branch + ".zip"] = "";
		std::string shown;
		const EsDownload what = { view(address), view("/x.zip"), view("x"), 0 };
		CHECK(es_download_repository(&web, view(branch), &what, &shown, append), json);
		const std::string percent = std::to_string(size > 0 ? std::min<int64_t>(3000 * 100 / size, 100) : 0);
		CHECK(shown == (size > 0 ? "xx >>> " + percent + " %" : "x"), json + shown);
	}
}   // namespace

int main()
{
	size_t themes = 0;
	for (int i = 0; i < 20000; ++i)
	{
		themes += compareThemes();
		compareRepository();
	}
	CHECK(themes > 20000, "too few themes");
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
