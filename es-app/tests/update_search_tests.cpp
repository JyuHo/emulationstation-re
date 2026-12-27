// Unit tests of the search of the latest release of a channel (updates/Release), with made-up answers of GitHub.
// Built with -DES_TESTS=ON, run with ctest.

#include "FakeWeb.h"
#include "updates/Release.h"

#include <cstdio>
#include <string>

using namespace selfupdate;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (condition)
			return;
		std::fprintf(stderr, "update_search_tests.cpp:%d: CHECK(%s) failed\n", line, expression);
		++failures;
	}

#define CHECK(x) check((x), #x, __LINE__)

	const std::string RELEASES = "https://github.com/a/es/releases";
	const std::string LIST = "https://api.github.com/repos/a/es/releases?per_page=100";

	// The version that the beta channel asks for
	std::string newestTag(const std::string& list)
	{
		FakeWeb web;
		web.answers[LIST] = list;
		findRelease(web.web(), RELEASES, true);
		CHECK(web.asked.front() == LIST && web.logged.size() == 1);
		if (web.asked.size() < 2)
			return "";
		const std::string address = web.asked[1];
		const std::string start = RELEASES + "/download/";
		CHECK(address.starts_with(start) && address.ends_with("/latest.json"));
		return address.substr(start.size(), address.size() - start.size() - 12);
	}

	void testChannels()
	{
		FakeWeb web;
		web.answers[LIST] = R"([ { "tag_name": "v4.0.0-beta.2" }, { "tag_name": "v3.5.1" } ])";
		web.answers[RELEASES + "/download/v4.0.0-beta.2/latest.json"] = R"({ "format": 1, "version": "4.0.0-beta.2" })";
		web.answers[RELEASES + "/latest/download/latest.json"] = R"({ "format": 1, "version": "3.5.1" })";
		const auto beta = findRelease(web.web(), RELEASES, true);
		CHECK(beta && beta->version == "4.0.0-beta.2");
		web.asked.clear();
		const auto stable = findRelease(web.web(), RELEASES, false);
		CHECK(stable && stable->version == "3.5.1");
		CHECK(web.asked.size() == 1 && web.logged.empty());   // not the API of GitHub

		web.answers.clear();
		std::string error;
		CHECK(!findRelease(web.web(), RELEASES, true, &error) && error == "not found");
		CHECK(web.logged.size() == 1);
	}

	void testNewest()
	{
		CHECK(newestTag(R"([ { "tag_name": "v3.2.9" }, { "tag_name": "v4.0.0-alpha.2" }, { "tag_name": "v4.0.0-alpha.10" } ])") == "v4.0.0-alpha.10");
		CHECK(newestTag(R"([ { "tag_name": "v4.0.0-rc1" }, { "tag_name": "v4.0.0" }, { "tag_name": "v3.10.0" } ])") == "v4.0.0");
		CHECK(newestTag(R"([ { "tag_name": "nightly" }, { "tag_name": "v9/../x" }, { "tag_name": 5 }, 5, { "tag_name": "v1.0" } ])") == "v1.0");
		CHECK(newestTag("[]").empty());
		CHECK(newestTag(R"({ "message": "API rate limit exceeded" })").empty());
		CHECK(newestTag("not json").empty());
	}
}   // namespace

int main()
{
	testNewest();
	testChannels();

	if (failures == 0)
		std::printf("update search tests passed\n");
	return failures ? 1 : 0;
}
