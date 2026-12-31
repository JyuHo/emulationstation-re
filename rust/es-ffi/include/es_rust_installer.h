#pragma once
#ifndef ES_RUST_INSTALLER_H
#define ES_RUST_INSTALLER_H

// Part of es_rust.h: the pages that install themes, bezels, emulators and cores (es-utils/src/installer_rows.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	enum class EsInstallState : uint8_t
	{
		Available,
		Installed,
		UpdateAvailable,
		System,   // installed by the distribution
	};
	EsText es_installer_sign(EsInstallState state, bool isPending, bool isCurrent);

	// The texts come in pieces, put end to end
	typedef void (*EsSay)(void* context, EsRowLabel piece);

	bool es_is_current_theme(EsText setting, EsText name, EsText address);
	struct EsInstallTheme
	{
		EsText author;
		EsText date;
		EsText address;
		int32_t size;   // in megabytes, or 0
		int32_t stars;
		bool isCurrent;
		bool isPending;
	};
	void es_theme_details(const EsInstallTheme* theme, void* context, EsSay say);
	void es_bezel_details(EsText repository, bool isPending, void* context, EsSay say);

	enum class EsInstallBuildKind : uint8_t
	{
		None,   // it needs Flatpak
		AppImage,
		Archive,
		Flatpak,
	};
	struct EsInstallBuild
	{
		EsInstallBuildKind kind;
		EsText version;
		EsText size;   // or empty
	};
	void es_build_text(const EsInstallBuild* build, void* context, EsSay say);
	struct EsInstallProgram
	{
		EsInstallState state;
		bool isPending;
		EsText description;
		const EsInstallBuild* build;   // null for a core
		EsText version;                // of a core
		EsText systems;
	};
	void es_program_details(const EsInstallProgram* program, void* context, EsSay say);

	enum class EsInstallChoice : uint8_t
	{
		Install,
		Update,
		Remove,
	};
	// "isUsed" for what cannot be removed
	void es_installer_choices(EsInstallState state, bool isUsed, void* context, void (*add)(void* context, EsInstallChoice choice));
	bool es_bezels_after(EsText current, bool isInstalled, void* out, EsAppend append);   // false if they stay

	enum class EsInstallKind : uint8_t
	{
		Theme,
		Program,
		Bezel,
	};
	// The heights of the fonts
	struct EsInstallSizes
	{
		float windowWidth;
		float screenHeight;
		float titleFont;
		float detailsFont;
	};
	struct EsInstallColumns
	{
		float widths[5];   // parts of the window
		float pictureWidth;
		float detailsWidth;
	};
	EsInstallColumns es_installer_columns(EsInstallKind kind, const EsInstallSizes* sizes);
	struct EsInstallLines
	{
		float height;
		float heights[4];   // parts of the height. 0 is what the others leave
		float pictureHeight;
	};
	EsInstallLines es_installer_lines(EsInstallKind kind, const EsInstallSizes* sizes, float title, float details);
	bool es_theme_tab_shows(uint8_t tab, bool isInstalled);   // 0 all, 1 installed, 2 available
	EsInstallState es_theme_open_state(bool isInstalled);     // UpdateAvailable or Available
	void es_installer_title(EsText name, void* out, EsAppend append);   // spaces instead of underscores
	// The shared page of the installers (es-utils/src/installer_rows.rs)
	struct EsInstallPlacement
	{
		float width;
		float height;
		float x;
		float y;
	};
	EsInstallPlacement es_installer_page_placement(float screenWidth, float screenHeight, bool fullScreen);
	struct EsInstallPageHeights
	{
		float row0;
		float row1;
		float row3;
		float headerTitle;
		float headerSubtitle;
		float headerSpace;
	};
	EsInstallPageHeights es_installer_page_heights(float sizeHeight, float screenHeight, float title, float subtitle, float buttons);
	enum class EsInstallReload : uint8_t
	{
		None,
		All,
		Installed,
		List,
	};
	enum class EsInstallReloadStep : uint8_t
	{
		None,
		Download,
		ReadInstalledAndShow,
		Show,
	};
	EsInstallReloadStep es_installer_reload_step(EsInstallReload reload);
	bool es_installer_tab_changed(size_t* shown, size_t index);
	enum class EsInstallListKey : uint8_t
	{
		None,
		Down,
		Up,
	};
	EsInstallListKey es_installer_list_key(bool down, bool up);
	EsInstallState es_installer_state_of_catalog(uint8_t state);   // state: catalog::State
	void es_installer_named_message(EsText name, EsText text, void* out, EsAppend append);

	// The page of the bezels (es-utils/src/installer_rows.rs)
	enum class EsBezelReload : uint8_t
	{
		None,
		Async,
		Silent,
	};
	EsBezelReload es_bezel_reload_step(int32_t code);
	bool es_bezel_is_content(int32_t contentType);
	bool es_bezel_content_installs(int32_t contentType);
	EsInstallState es_bezel_state(bool installed);
	void es_bezel_list_error(EsText error, void* context, EsSay say);
	void es_bezel_remove_text(EsText system, EsText error, int32_t code, void* context, EsSay say);

	// The page of the emulator catalog (es-utils/src/catalog.rs)
	enum class EsCatalogOpenAction : uint8_t
	{
		Choices,
		System,
		FlatpakOnly,
	};
	EsCatalogOpenAction es_catalog_emulator_open(uint8_t state, bool hasBuild);   // state: catalog::State
	EsCatalogOpenAction es_catalog_core_open(uint8_t state);
	void es_catalog_emulator_open_text(EsCatalogOpenAction action, void* context, EsSay say);
	void es_catalog_core_open_text(EsCatalogOpenAction action, void* context, EsSay say);
	void es_catalog_remove_question(EsText name, void* context, EsSay say);
	void es_catalog_empty_text(bool hasCatalog, EsText error, void* context, EsSay say);
	bool es_catalog_is_emulator_content(int32_t contentType);
	bool es_catalog_open_text(uint8_t state, bool hasBuild, bool isCore, void* context, EsSay say);
	void es_catalog_core_subtitle(EsText id, EsText version, void* out, EsAppend append);

}

#endif   // ES_RUST_INSTALLER_H
