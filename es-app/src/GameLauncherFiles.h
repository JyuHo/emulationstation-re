#pragma once
#ifndef ES_APP_GAME_LAUNCHER_FILES_H
#define ES_APP_GAME_LAUNCHER_FILES_H

#include <string>

// The installed files of the emulators, for the matches that check that both players have the same ones
namespace GameLauncher
{
	// The file of a libretro core, or nothing when it is not installed
	std::string coreFile(const std::string& core);

	// The file of the program that runs Flycast, or nothing
	std::string flycastFile();
}   // namespace GameLauncher

#endif   // ES_APP_GAME_LAUNCHER_FILES_H
