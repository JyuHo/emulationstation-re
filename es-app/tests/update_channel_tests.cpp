// Unit tests of the version that the update channels offer (updates/VersionSuffix, updates/ReleaseList).
// Built with -DES_TESTS=ON, run with ctest.

#include "updates/Release.h"
#include "updates/ReleaseList.h"
#include "updates/VersionSuffix.h"

#include <cstdio>

using namespace selfupdate;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (condition)
			return;
		std::fprintf(stderr, "update_channel_tests.cpp:%d: CHECK(%s) failed\n", line, expression);
		++failures;
	}

#define CHECK(x) check((x), #x, __LINE__)

	void testSuffixes()
	{
		CHECK(compareSuffixes("beta.2", "beta.10") < 0);
		CHECK(compareSuffixes("beta.10", "beta.2") > 0);
		CHECK(compareSuffixes("beta.02", "beta.2") == 0);
		CHECK(compareSuffixes("rc1", "rc2") < 0);
		CHECK(compareSuffixes("alpha", "alpha.2") < 0);
		CHECK(compareSuffixes("alpha.10", "beta") < 0);
	}

	void testVersions()
	{
		CHECK(compareVersions("4.0.0-beta.10", "4.0.0-beta.2") > 0);
		CHECK(compareVersions("4.0.0-beta.10", "4.0.0") < 0);
		CHECK(compareVersions("4.0.0-alpha.2-5-gabcdef0", "4.0.0-alpha.2") > 0);
		CHECK(compareVersions("4.0.0-alpha.2-5-gabcdef0", "4.0.0-alpha.3") < 0);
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
	testSuffixes();
	testVersions();
	testNewest();

	if (failures == 0)
		std::printf("update channel tests passed\n");
	return failures ? 1 : 0;
}
