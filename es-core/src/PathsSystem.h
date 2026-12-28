#pragma once
#ifndef ES_CORE_PATHS_SYSTEM_H
#define ES_CORE_PATHS_SYSTEM_H

#include <string>
#include <vector>

// Where the system wants the files of a program, for Paths. The folders may not exist.
namespace PathsSystem
{
	struct UserFolders
	{
		std::string config;
		std::string data;   // user data; on Windows portable, the library folder (games, saves, BIOS, screenshots...)
		std::string cache;
		std::string state;
		std::string media;       // themes, music, shaders, decorations... (the data folder on Linux and the Windows fallback)
		std::string emulators;   // installed standalone emulators (data/emulators on Linux, emulators/standalone on Windows portable)
		std::string cores;       // libretro cores (data/cores on Linux, emulators/cores on Windows portable)
		std::string games;       // the default folder of the games (home/ROMs, or library/roms on Windows portable)
	};

	std::string program(const std::string& command);             // the file of ES, command: how it was started
	std::string filesFolder(const std::string& programFolder);   // what ES brings: near its program, or in runtime/data/ on Windows
	std::string home();                                          // empty if the system does not say
	// isHomeChosen: with --home, all of them are in that folder
	UserFolders userFolders(const std::string& home, bool isHomeChosen);
	// For the files of this session. Windows has no folder for them: it is in the state folder.
	std::string runtimeFolder(const std::string& state);

	// Most important first
	std::vector<std::string> configFolders();
	std::vector<std::string> dataFolders();
	std::vector<std::string> videoFilterFolders();   // of RetroArch
}   // namespace PathsSystem

#endif   // ES_CORE_PATHS_SYSTEM_H
