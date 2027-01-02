#pragma once
#ifndef ES_RUST_CATALOG_INSTALLER_H
#define ES_RUST_CATALOG_INSTALLER_H

// The installer of the emulators and of the cores. The code is in rust/es-utils/src/catalog_installer

#include "es_rust.h"
#include "es_rust_downloads.h"

extern "C"
{
	enum class EsCatalogPlace : uint8_t
	{
		Address,   // of the catalog that the player chose, or nothing
		Architecture,
		Emulators,
		Cores,
		Cache,
		Home,
		Games,
		PresentGames,   // the same, or nothing if its disk is not there
		Saves,
		Bios,
		Config,    // where ES writes its settings
		Systems,   // es_systems.cfg
		Program,   // where ES is
	};

	// What the installer needs from the rest of ES. Any thread can call the functions, which never throw
	struct EsCatalogHost
	{
		EsWeb web;
		void (*log)(uint8_t level, EsText text);
		void (*translate)(EsText text, void* out, EsAppend append);
		void (*place)(EsCatalogPlace place, void* out, EsAppend append);
		void (*systemFolders)(void* out, EsAppend add);   // of the computer: those of the settings, then those of the data
		int32_t (*hasMatch)(EsText expression, EsText name);   // 1 or 0, or -1 if the regular expression is wrong
	};

	// Downloads the catalog, or reads the last one. False if there is none: the reader received what the player reads
	bool es_catalog_fetch(const EsCatalogHost* host, const EsCatalogReader* reader);
	void es_catalog_installed(const EsCatalogHost* host, void* out, void (*add)(void* out, const EsInstalledItem* item));
	void es_catalog_follow_moved_folder(const EsCatalogHost* host);
	bool es_catalog_has_flatpak(const EsCatalogHost* host);
	// "kind" and "version": what ES installed
	EsCatalogState es_catalog_emulator_state(const EsCatalogHost* host, EsBuilds builds, EsTexts binaries, bool isInstalled, EsText kind, EsText version);
	EsCatalogState es_catalog_core_state(const EsCatalogHost* host, EsText id, EsText version, bool isInstalled, EsText installedVersion);
	bool es_catalog_has_own_files(const EsCatalogHost* host, EsText id);
	bool es_catalog_lacks_visual_cpp(const EsCatalogHost* host, EsText id);

	enum class EsCatalogWork : int32_t
	{
		InstallEmulator,
		UninstallEmulator,   // its settings and its saves stay
		EraseEmulator,
		InstallCore,
		UninstallCore,
		InstallVisualCpp,
	};
	// Can take minutes. "report" receives what to show. False if it fails, and "append" then receives what the player reads
	bool es_catalog_work(const EsCatalogHost* host, EsCatalogWork work, EsText id, void* out, EsAppend report, void* error, EsAppend append);
}

#endif   // ES_RUST_CATALOG_INSTALLER_H
