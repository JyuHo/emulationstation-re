#pragma once

// What follows the numbers of a pre-release: "beta.2" in 4.0.0-beta.2.

#include <string>

namespace selfupdate
{
	// < 0 when a is older than b, 0 when equal, > 0 when newer. They are compared as texts, but their
	// numbers as numbers: alpha < alpha.2 < alpha.10 < beta < rc1.
	int compareSuffixes(std::string a, std::string b);
}   // namespace selfupdate
