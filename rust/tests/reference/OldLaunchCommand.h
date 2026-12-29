#pragma once
#ifndef ES_REFERENCE_OLD_LAUNCH_COMMAND_H
#define ES_REFERENCE_OLD_LAUNCH_COMMAND_H

// The C++ code of FileDataLaunch.cpp and FileDataLaunchGame.cpp that es-utils/src/launch_command.rs replaced. The games
// and the settings are replaced by their texts.

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace OldLaunchCommand
{
	enum NetPlayMode
	{
		DISABLED,
		CLIENT,
		SERVER,
		SPECTATOR
	};

	struct Launch
	{
		std::string command;
		std::string systemName;
		std::string systemFullName;
		std::string emulator;
		std::string core;
		bool forceCore;
		std::string rom;
		std::string rom_raw;
		std::string basename;
		std::string gameName;
		std::string fileInfo;   // empty: it could not be written
		std::string controllersConfig;
		bool includeControllers;
		bool isNetplaySupported;
		int monitorId;
		int netPlayMode;
		int port;
		std::string ip;
		std::string session;
		std::string netplayClientPassword;
	};

	inline std::string replace(std::string text, const std::string& what, const std::string& with)
	{
		size_t position = 0;
		while ((position = text.find(what, position)) != std::string::npos)
		{
			text.replace(position, what.length(), with);
			position += with.length();
		}
		return text;
	}

	inline std::string shellQuote(const std::string& text)
	{
		return "'" + replace(text, "'", "'\\''") + "'";
	}

	inline std::string command(const Launch& options)
	{
		std::string command = options.command;

		if (options.forceCore)
		{
			if (command.find("%EMULATOR%") == std::string::npos && command.find("-emulator") == std::string::npos)
				command = command + " -emulator %EMULATOR%";

			if (command.find("%CORE%") == std::string::npos && command.find("-core") == std::string::npos)
				command = command + " -core %CORE%";
		}

		command = replace(command, "%SYSTEM%", options.systemName);
		command = replace(command, "%ROM%", options.rom);
		command = replace(command, "%BASENAME%", options.basename);
		command = replace(command, "%ROM_RAW%", options.rom_raw);
		command = replace(command, "%EMULATOR%", options.emulator);
		command = replace(command, "%CORE%", options.core);
		command = replace(command, "%HOME%", "${ES_HOME}");
		command = replace(command, "%GAMENAME%", shellQuote(options.gameName));
		command = replace(command, "%SYSTEMNAME%", shellQuote(options.systemFullName));

		if (command.find("%GAMEINFOXML%") != std::string::npos && !options.fileInfo.empty())
			command = replace(command, "%GAMEINFOXML%", options.fileInfo);
		else
			command = replace(command, "%GAMEINFOXML%", "");

		if (options.includeControllers)
			command = replace(command, "%CONTROLLERSCONFIG%", options.controllersConfig);

		if (options.netPlayMode != DISABLED && (options.forceCore || options.isNetplaySupported) && command.find("%NETPLAY%") == std::string::npos)
			command = command + " %NETPLAY%";

		if (options.netPlayMode == CLIENT || options.netPlayMode == SPECTATOR)
		{
			std::string mode = (options.netPlayMode == SPECTATOR ? "spectator" : "client");
			std::string pass;

			if (!options.netplayClientPassword.empty())
				pass = " -netplaypass " + shellQuote(options.netplayClientPassword);

			std::string session;
			if (!options.session.empty())
				session = " -netplaysession " + shellQuote(options.session);

			command = replace(command, "%NETPLAY%", "-netplaymode " + mode + " -netplayport " + std::to_string(options.port) + " -netplayip " + shellQuote(options.ip) + session + pass);
		}
		else if (options.netPlayMode == SERVER)
			command = replace(command, "%NETPLAY%", "-netplaymode host");
		else
			command = replace(command, "%NETPLAY%", "");

		if (options.monitorId >= 0 && command.find(" -system ") != std::string::npos)
			command = command + " -monitor " + std::to_string(options.monitorId);

		return command;
	}

	// The two values of the list after a game
	inline std::pair<std::string, std::string> played(const std::string& playCount, const std::string& gameTimeOfList, long elapsedSeconds)
	{
		std::pair<std::string, std::string> values(playCount, gameTimeOfList);
		int timesPlayed = atoi(playCount.c_str()) + 1;
		values.first = std::to_string(static_cast<long long>(timesPlayed));

		long gameTime = atoi(gameTimeOfList.c_str()) + elapsedSeconds;
		if (elapsedSeconds >= 10)
			values.second = std::to_string(static_cast<long>(gameTime));
		return values;
	}

	struct SaveState
	{
		std::string fileName;
		int64_t creationDate;
		int slot;
	};

	inline int64_t restartPlace(const std::vector<SaveState>& states, const std::string& restartFile, int64_t restartTime, int restartSlot)
	{
		auto find = [&states](const std::function<bool(const SaveState*)>& match) -> const SaveState*
		{
			for (const SaveState& state : states)
				if (match(&state))
					return &state;
			return nullptr;
		};

		const SaveState* restart = find([restartTime](const SaveState* state)
		    { return state->creationDate == restartTime; });
		if (restart == nullptr)
			restart = find([&restartFile](const SaveState* state)
			    { return state->fileName == restartFile; });
		if (restart == nullptr)
			restart = find([restartSlot](const SaveState* state)
			    { return state->slot == restartSlot; });
		return restart == nullptr ? -1 : restart - states.data();
	}
}   // namespace OldLaunchCommand

#endif   // ES_REFERENCE_OLD_LAUNCH_COMMAND_H
