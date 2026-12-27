#pragma once
#ifndef ES_APP_LAUNCH_LOCK_H
#define ES_APP_LAUNCH_LOCK_H

#include "es-launcher/LaunchContext.h"

#include <optional>

struct LaunchGameOptions;
struct VersusMatch;

// What a challenge and a match against a friend change in a launch
namespace LaunchLock
{
	// The configuration that nobody can change during the game, or nothing for a usual game
	std::optional<es::launcher::Challenge> read(const LaunchGameOptions& options);

	es::launcher::Netplay readMatch(const VersusMatch& match);
}   // namespace LaunchLock

#endif   // ES_APP_LAUNCH_LOCK_H
