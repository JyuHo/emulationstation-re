#pragma once

// The versions that the user wants to be offered (setting UpdateChannel): "stable" for the releases,
// "beta" for the newest version, pre-releases included.

#include <string>

namespace selfupdate
{
	// "stable" or "beta", as es-re-update takes it
	std::string channel();

	// The address of the latest.json of the channel. Empty, with the reason, if it cannot be found
	std::string latestUrl(std::string* error);
}   // namespace selfupdate
