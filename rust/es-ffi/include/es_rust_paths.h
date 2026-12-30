#pragma once
#ifndef ES_RUST_PATHS_H
#define ES_RUST_PATHS_H

// Where ES keeps its files (es-utils/src/paths.rs): the user and system folders, the defaults, the
// emulationstation.ini file, the lookups and the folders made at startup. The rules are in Rust; the OS
// folders (PathsSystem.cpp) and the disk come from the host functions below.

#include "es_rust_text.h"

enum EsPathsField : uint8_t
{
	ES_PATHS_CONFIG = 0,
	ES_PATHS_DATA,
	ES_PATHS_CACHE,
	ES_PATHS_STATE,
	ES_PATHS_RUNTIME,
	ES_PATHS_MEDIA,
	ES_PATHS_EMULATORS,
	ES_PATHS_CORES,
	ES_PATHS_DEFAULT_ROMS,
	ES_PATHS_CHOSEN_ROMS,
	ES_PATHS_ROOT,
	ES_PATHS_SYSTEM_CONF_FILE,
	ES_PATHS_LOG,
	ES_PATHS_SCREENSHOTS,
	ES_PATHS_SAVES,
	ES_PATHS_MUSIC,
	ES_PATHS_USER_MUSIC,
	ES_PATHS_THEMES,
	ES_PATHS_USER_THEMES,
	ES_PATHS_KEYBOARD_MAPPINGS,
	ES_PATHS_USER_KEYBOARD_MAPPINGS,
	ES_PATHS_DECORATIONS,
	ES_PATHS_USER_DECORATIONS,
	ES_PATHS_SHADERS,
	ES_PATHS_USER_SHADERS,
	ES_PATHS_VIDEO_FILTERS,
	ES_PATHS_USER_VIDEO_FILTERS,
	ES_PATHS_EMULATIONSTATION,
	ES_PATHS_TIMEZONES,
	ES_PATHS_BIOS,
	ES_PATHS_RETROACHIEVEMENT_SOUNDS,
	ES_PATHS_USER_RETROACHIEVEMENT_SOUNDS,
	ES_PATHS_USER_MANUAL,
	ES_PATHS_VERSION_INFO,
	ES_PATHS_KODI,
	ES_PATHS_ROMS,   // the chosen folder, else the usual one
};

enum EsPathsList : uint8_t
{
	ES_PATHS_SYSTEM_CONFIG = 0,
	ES_PATHS_SYSTEM_DATA,
	ES_PATHS_ABSENT_FOLDERS,
};

struct EsPathsHost
{
	void* context;

	// PathsSystem
	void (*home)(void* context, void* out, EsAppend append);
	void (*filesFolder)(void* context, EsText folder, void* out, EsAppend append);
	// Gives the eight folders of PathsSystem::UserFolders in order: config, data, cache, state, media,
	// emulators, cores, games
	void (*userFolders)(void* context, EsText home, bool isHomeChosen, void* out, EsAppend add);
	void (*runtimeFolder)(void* context, EsText state, void* out, EsAppend append);
	void (*configFolders)(void* context, void* out, EsAppend add);
	void (*dataFolders)(void* context, void* out, EsAppend add);
	void (*videoFilterFolders)(void* context, void* out, EsAppend add);
	void (*cwd)(void* context, void* out, EsAppend append);

	// The disk
	bool (*exists)(void* context, EsText path);
	bool (*isDirectory)(void* context, EsText path);
	bool (*isRegularFile)(void* context, EsText path);
	bool (*createDirectory)(void* context, EsText path);
	void (*listFolder)(void* context, EsText path, void* out, EsAppend add);
	bool (*copyFile)(void* context, EsText from, EsText to);
	void (*setMode)(void* context, EsText path, uint32_t mode);
	void (*readLines)(void* context, EsText path, void* out, EsAppend add);
	void (*readText)(void* context, EsText path, void* out, EsAppend append);
	bool (*entryExists)(void* context, EsText path);
	bool (*entryIsDirectory)(void* context, EsText path);
	bool (*rename)(void* context, EsText from, EsText to);
	bool (*createFolderAll)(void* context, EsText path);
	void (*writeStderr)(void* context, EsText text);

	bool windowsPaths;   // paths can start by C: or //computer
};

struct EsPaths;

extern "C"
{
	EsPaths* es_paths_new(void);
	void es_paths_free(EsPaths* paths);

	// Before the instance of Paths is made, as Paths::setHomePath and Paths::setExePath are called before
	void es_paths_set_home(EsPaths* paths, const EsPathsHost* host, EsText path, void* out, EsAppend append);
	void es_paths_get_home(const EsPaths* paths, const EsPathsHost* host, void* out, EsAppend append);
	void es_paths_set_exe(EsPaths* paths, const EsPathsHost* host, EsText path, void* out, EsAppend append);
	void es_paths_get_exe(const EsPaths* paths, void* out, EsAppend append);

	// The constructor of Paths: the user folders, the defaults and emulationstation.ini
	void es_paths_initialize(EsPaths* paths, const EsPathsHost* host);

	void es_paths_field(const EsPaths* paths, uint8_t field, void* out, EsAppend append);
	void es_paths_list(const EsPaths* paths, uint8_t list, void* out, EsAppend add);

	// The values that C++ changed through its references
	struct EsPathsMirror
	{
		EsText chosenRomsPath;
		EsText rootPath;
		EsText systemConfFilePath;
		EsText logPath;
		EsText screenShotsPath;
		EsText saveStatesPath;
		EsText musicPath;
		EsText userMusicPath;
		EsText themesPath;
		EsText userThemesPath;
		EsText keyboardMappingsPath;
		EsText userKeyboardMappingsPath;
		EsText decorationsPath;
		EsText userDecorationsPath;
		EsText shadersPath;
		EsText userShadersPath;
		EsText videoFiltersPath;
		EsText userVideoFiltersPath;
		EsText retroachievementSounds;
		EsText userRetroachievementSounds;
		EsText emulationStationPath;
		EsText timeZonesPath;
		EsText kodiPath;
		EsText biosPath;
		EsText versionInfoPath;
		EsText userManualPath;
		EsTexts absentFolders;
	};
	void es_paths_sync(EsPaths* paths, const EsPathsMirror* mirror);

	bool es_paths_is_absent(const EsPaths* paths, EsText path);
	void es_paths_find_system_file(const EsPaths* paths, const EsPathsHost* host, EsText file, void* out, EsAppend append);
	void es_paths_find_emulationstation_file(const EsPaths* paths, const EsPathsHost* host, EsText file, void* out, EsAppend append);

	bool es_paths_create_user_directories(EsPaths* paths, const EsPathsHost* host);
	void es_paths_install_default_games(EsPaths* paths, const EsPathsHost* host, EsText romsFolder);
	void es_paths_load_custom_configuration(EsPaths* paths, const EsPathsHost* host, bool overridesOnly);

	// The operations of the standard folders of the ROMs that were already in Rust (rom_folders.rs), so
	// the names are read as bytes on Windows too
	bool es_paths_entry_exists(EsText path);
	bool es_paths_entry_is_directory(EsText path);
	bool es_paths_rename(EsText from, EsText to);
	bool es_paths_create_folder_all(EsText path);
	// The whole text without its UTF-8 mark, as files::read_text gives it (empty if unreadable)
	void es_paths_read_text(EsText path, void* out, EsAppend append);
}

#endif   // ES_RUST_PATHS_H
