#pragma once

// The versions that the user wants to be offered (setting UpdateChannel): "stable" for the releases,
// "beta" for the newest version, pre-releases included.

#include <string>

namespace selfupdate
{
	// "stable" or "beta", as es-re-update takes it
	std::string channel();
}   // namespace selfupdate
