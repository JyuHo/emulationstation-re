#pragma once
#ifndef ES_RUST_APP_CUSTOM_FILTERS_H
#define ES_RUST_APP_CUSTOM_FILTERS_H

// Residual rules of es-app moved to Rust: custom features, filter summary, metadata import and fallbacks,
// random playlist, language parser preparation, emulator rules, content files, network battery update and
// launch emulator selection. None of these declarations are in the umbrella es_rust.h.

#include "es_rust_text.h"

struct EsMetadata;     // of es_rust.h
struct EsFilters;      // of es_rust.h
struct EsNetworkPad;   // of es_rust.h

extern "C"
{
	// An option of es_features*.cfg: its availability and choices depend on a setting.
	struct EsCustomFeatureSettingsHost
	{
		void* context;
		void (*get)(void* context, EsText key, void* out, EsAppend append);
	};
	bool es_custom_feature_available(EsText requiredSetting, const EsCustomFeatureSettingsHost* settings);

	struct EsCustomFeatureChoiceView
	{
		EsText name;
		EsText value;
	};
	void es_custom_feature_choices(EsText requiredSetting, const EsCustomFeatureChoiceView* choices, size_t count,
	    const EsCustomFeatureSettingsHost* settings, void* out, void (*add)(void* out, EsText name, EsText value));

	bool es_custom_features_has(EsTexts values, EsText name, bool global);
	// Sorts the places of the features by their order, keeping equal orders in their initial sequence.
	void es_custom_features_sorted_places(const int32_t* orders, size_t count, size_t* places);

	// The summary of the active filters shown in a list header.
	struct EsFilterDisplayDecl
	{
		int32_t filter;   // as FilterIndexType
		EsText label;     // localized menu label
	};
	void es_filters_display_label(const EsFilters* filters, bool includeText, EsText searchLabel,
	    const EsFilterDisplayDecl* decls, size_t declCount,
	    void* context, bool (*genreName)(void* context, EsText id, void* out, EsAppend append),
	    void* out, EsAppend append);

	struct EsFilterUiModeHost
	{
		void* context;
		bool (*forceDisableFilters)(void* context);
		bool (*isKid)(void* context);
	};
	void es_filters_apply_ui_mode(EsFilters* filters, const EsFilterUiModeHost* host);

	// The fields of games that ScreenScraper must not overwrite, one bit for each MetaDataId.
	struct EsScraperSettingsHost
	{
		void* context;
		void (*string)(void* context, EsText key, void* out, EsAppend append);
		bool (*boolean)(void* context, EsText key);
	};
	uint64_t es_metadata_skipped_scraped_medias(const EsScraperSettingsHost* settings);

	// Fallbacks of the genre and sort name of a game.
	void es_metadata_genre_with_fallback(const EsMetadata* fields, EsText resolved, void* out, EsAppend append);
	void es_metadata_sort_name(const EsMetadata* fields, void* context, void (*name)(void* context, void* out, EsAppend append),
	    void* out, EsAppend append);

	// The paths of the random background playlist of a system.
	struct EsRandomPlaylistMediaHost
	{
		void* context;
		size_t (*fileCount)(void* context);
		// kind: as SystemRandomPlaylist::PlaylistType
		void (*media)(void* context, size_t file, uint8_t kind, void* out, EsAppend append);
	};
	void es_random_playlist_paths(uint8_t kind, const EsRandomPlaylistMediaHost* host, void* out, EsAppend add);
	// -1 when the index is outside the list or when no path exists
	int32_t es_random_playlist_choose(EsTexts paths, int32_t index, void* context, bool (*exists)(void* context, EsText path));

	// Prepares the name parsed by the language parser. False when the game has no language to read.
	bool es_language_prepare_name(EsText rom, bool imageViewer, bool arcadeOrNeogeo,
	    void* context, void (*realName)(void* context, EsText stem, void* out, EsAppend append),
	    void* out, EsAppend append);
	// Whether detectLanguageAndRegion reads the name of a game
	bool es_language_should_detect(bool overwrite, const EsMetadata* fields, bool isCollection, bool isFolder);

	// Emulator rules
	bool es_game_command_has_netplay(EsText command);
	struct EsAppEmulatorCores
	{
		size_t coreCount;
	};
	bool es_emulators_has_selection(bool isCollection, bool ignoresPlatform, const EsAppEmulatorCores* emulators, size_t count);

	struct EsAppCoreExtensions
	{
		EsText name;
		EsTexts incompatible;
	};
	struct EsAppEmulatorExtensions
	{
		EsText name;
		EsTexts incompatible;
		const EsAppCoreExtensions* cores;
		size_t coreCount;
	};
	bool es_game_extension_compatible(EsText path, EsText emulator, EsText core,
	    const EsAppEmulatorExtensions* emulators, size_t count);
	// Whether the hashes of a game are read from the content of its archive
	bool es_platforms_extract_hashes(const uint32_t* platforms, size_t count);

	// Whether a game has files named by its own file (.cue, .m3u, .ccd or .gdi)
	bool es_file_has_content_files(EsText path, bool isSource, EsTexts extensions);

	// Normalizes the batteries of the new reading (in place) and tells whether the list changed since the old one.
	bool es_network_pads_update(const EsNetworkPad* oldPads, size_t oldCount, EsNetworkPad* newPads, size_t newCount);

	// The emulator and core of a launch.
	struct EsGameSaveStateInput
	{
		bool hasInfo;
		bool isSlotValid;
		EsText emulator;
		EsText core;
		void* activeContext;
		bool (*isActive)(void* activeContext);
	};
	typedef void (*EsGameCorePairAdd)(void* out, EsText emulator, EsText core);
	struct EsGameNetplayInput
	{
		bool isClient;
		EsText requestedCore;
		void* coreContext;
		void (*eachCore)(void* coreContext, void* out, EsGameCorePairAdd add);
	};
	struct EsSelectedEmulator
	{
		EsText emulator;
		EsText core;
	};
	EsSelectedEmulator es_game_select_emulator(EsText gameEmulator, EsText gameCore,
	    bool hasChallenge, EsText challengeCore, bool hasVersus, bool versusFlycast, EsText versusCore,
	    const EsGameSaveStateInput* saveState, const EsGameNetplayInput* netplay);
}

#endif   // ES_RUST_APP_CUSTOM_FILTERS_H
