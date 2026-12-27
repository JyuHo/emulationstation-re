#pragma once
#ifndef ES_APP_LAUNCH_GAME_OPTIONS_H
#define ES_APP_LAUNCH_GAME_OPTIONS_H

#include "SaveState.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Challenge;
struct VersusMatch;

enum NetPlayMode
{
	DISABLED,
	CLIENT,
	SERVER,
	SPECTATOR
};

// How a game is started: NetPlay, a save state, a challenge or a match
struct LaunchGameOptions
{
	LaunchGameOptions()
	{
		netPlayMode = NetPlayMode::DISABLED;
		port = 0;
		saveStateInfo = nullptr;
		isSaveStateInfoTemporary = false;
		forceShowSaveState = false;
		versionSelected = false;
	}

	int netPlayMode;
	std::string ip;
	int port;
	std::string session;

	std::string core;
	std::string netplayClientPassword;

	SaveState* saveStateInfo;
	bool isSaveStateInfoTemporary;
	bool forceShowSaveState;
	bool versionSelected;   // parent / clone group: the version to launch is already chosen

	std::shared_ptr<const Challenge> challenge;   // played for its ranking: the emulator is locked
	std::vector<int64_t> challengeScores;         // the scores to beat
	std::shared_ptr<const VersusMatch> versus;    // a match against a friend: the emulator is locked too

	// No save state, control center, nor RomM saves
	bool isLocked() const
	{
		return challenge != nullptr || versus != nullptr;
	}
};

#endif   // ES_APP_LAUNCH_GAME_OPTIONS_H
