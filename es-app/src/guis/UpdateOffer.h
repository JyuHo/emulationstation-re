#pragma once

// What ES says about the last release of the channel, and the offer to install it.

#include "updates/Release.h"

#include <functional>
#include <string>

class Window;

namespace UpdateOffer
{
	// The stable channel is chosen with a pre-release installed
	bool isBackPossible();

	// Offers the release if it is newer, or if the stable channel goes back to it from a pre-release.
	// platform: the one of SelfUpdater
	void show(Window* window, const selfupdate::Release& release, const std::string& platform, const std::function<void()>& install);
}   // namespace UpdateOffer
