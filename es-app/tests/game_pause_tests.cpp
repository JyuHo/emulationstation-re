// When the game under the control center is stopped: once it has seen all the buttons released.
// Built with -DES_TESTS=ON, run with ctest.

#include "GamePause.h"

#include <cstdio>

namespace
{
	using Order = GamePause::Order;

	int failures = 0;

	void check(bool result, const char* what)
	{
		if (!result && ++failures <= 10)
			std::fprintf(stderr, "FAILED: %s\n", what);
	}

	// How long the game still runs when the buttons are held for this time
	int runs(int held)
	{
		GamePause pause;
		int now = 0;
		while (pause.follow(true, now < held, 16) != Order::Stop)
			now += 16;
		return now;
	}
}   // namespace

int main()
{
	check(runs(0) == 64, "no button is held");
	check(runs(160) == 224, "the buttons are released");
	check(runs(100000) == 1984, "a button that is always held");

	GamePause slow;
	check(slow.follow(true, true, 16) == Order::Nothing, "a button is held");
	check(slow.follow(true, false, 500) == Order::Nothing, "a long frame does not count for the release");
	check(slow.follow(true, false, 60) == Order::Stop, "the game saw the release");
	check(slow.follow(true, true, 60) == Order::Nothing, "it is already stopped");
	check(slow.follow(false, true, 16) == Order::Resume, "it resumes at once");
	check(slow.follow(false, true, 16) == Order::Nothing, "it resumes once");

	if (failures == 0)
		std::puts("game pause: OK");
	return failures == 0 ? 0 : 1;
}
