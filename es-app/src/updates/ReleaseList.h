#pragma once

// The list of releases of the GitHub API. GitHub leaves the pre-releases out of releases/latest, so
// the beta channel finds its version here. Without I/O, like Release.h.

#include <string>

namespace selfupdate
{
	// The tag of the newest version, pre-releases included. Empty if there is none. es-re-update
	// chooses in the same way.
	std::string newestTag(const std::string& json);
}   // namespace selfupdate
