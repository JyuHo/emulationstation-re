#pragma once
#ifndef ES_RUST_LAUNCH_COMMAND_H
#define ES_RUST_LAUNCH_COMMAND_H

// The command that starts a game, and what is kept after it (es-utils/src/launch_command.rs).

#include "es_rust.h"

extern "C"
{
	struct EsLaunchCommand
	{
		EsText command;   // of the system
		EsText system;
		EsText systemName;
		EsText emulator;
		EsText core;
		bool isCoreForced;   // it is the one of the host
		EsText rom;   // for the shell
		EsText romRaw;
		EsText basename;
		EsText gameName;
		EsText gameInfo;   // the file that describes the game, for the shell, or an empty text
		const EsText* controllers;   // null: %CONTROLLERSCONFIG% stays in the command
		bool addsOnline;   // even if the command has no %NETPLAY%
		int32_t monitor;   // or -1
		int32_t online;   // a NetPlayMode
		int32_t port;
		EsText address;
		EsText session;
		EsText password;
	};
	void es_launch_command(const EsLaunchCommand* launch, void* out, EsAppend append);

	// The new number of times, from what the list has. `total`: the new time in seconds, or -1 if the game was too short
	int32_t es_game_played(EsText times, EsText seconds, int64_t session, int64_t* total);

	struct EsChosenState
	{
		EsText file;
		int64_t date;
		int32_t slot;
	};
	struct EsChosenStates
	{
		const EsChosenState* items;
		size_t count;
	};
	int64_t es_state_find_again(EsChosenStates states, const EsChosenState* chosen);   // its place after the game, or -1
}

#endif   // ES_RUST_LAUNCH_COMMAND_H
