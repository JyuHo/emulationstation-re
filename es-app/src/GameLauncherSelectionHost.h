#pragma once
#ifndef ES_APP_GAME_LAUNCHER_SELECTION_HOST_H
#define ES_APP_GAME_LAUNCHER_SELECTION_HOST_H

#include "GameLauncher.h"

// The emulator and core of a launch, selected by the rules of Rust.
namespace GameLauncher
{
	Selection selectEmulatorFromRules(FileData* game, const LaunchGameOptions& options);
}

#endif   // ES_APP_GAME_LAUNCHER_SELECTION_HOST_H
