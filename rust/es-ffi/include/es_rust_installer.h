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
}

#endif   // ES_RUST_INSTALLER_H
