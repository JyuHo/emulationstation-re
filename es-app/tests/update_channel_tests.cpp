// Unit tests of the order of the versions that the update channels offer (updates/Release).
// Built with -DES_TESTS=ON, run with ctest.

#include "updates/Release.h"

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

	void testVersions()
	{
		CHECK(compareVersions("4.0.0-beta.10", "4.0.0-beta.2") > 0);
		CHECK(compareVersions("4.0.0-beta.02", "4.0.0-beta.2") == 0);
		CHECK(compareVersions("4.0.0-alpha", "4.0.0-alpha.2") < 0);
		CHECK(compareVersions("4.0.0-alpha.10", "4.0.0-beta") < 0);
		CHECK(compareVersions("4.0.0-beta.10", "4.0.0") < 0);
		CHECK(compareVersions("4.0.0-alpha.2-5-gabcdef0", "4.0.0-alpha.2") > 0);
		CHECK(compareVersions("4.0.0-alpha.2-5-gabcdef0", "4.0.0-alpha.3") < 0);
	}
}   // namespace

int main()
{
	testVersions();

	if (failures == 0)
		std::printf("update channel tests passed\n");
	return failures ? 1 : 0;
}
