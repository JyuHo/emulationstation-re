// Unit tests for Math::clamp. The number comes last: the header said that it came first, and the callers that
// believed it had no upper limit. Built with -DES_TESTS=ON, run with ctest.

#include "math/Misc.h"

#include <cstdio>

int main()
{
	struct Case
	{
		float number;
		float expected;
	};

	const Case tests[] = { { 5.0f, 5.0f }, { 0.0f, 1.0f }, { 16.0f, 9.0f } };
	int failures = 0;
	for (const Case& test : tests)
	{
		const float actual = Math::clamp(1.0f, 9.0f, test.number);
		if (actual != test.expected)
		{
			std::fprintf(stderr, "FAIL %f: got %f, expected %f\n", test.number, actual, test.expected);
			++failures;
		}
	}
	return failures == 0 ? 0 : 1;
}
