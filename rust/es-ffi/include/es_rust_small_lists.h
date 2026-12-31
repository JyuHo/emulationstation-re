#pragma once
#ifndef ES_RUST_SMALL_LISTS_H
#define ES_RUST_SMALL_LISTS_H

// Part of es_rust.h: the BIOS files that the emulators miss (es-utils/src/missing_bios.rs) and the favorite songs of the user
// (es-utils/src/favorite_songs.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	struct EsMissingBios
	{
		EsText status;   // INVALID, MISSING or UNTESTED
		EsText md5;
		EsText path;
	};
	// Gives each system of the answer of batocera-systems, then its files
	void es_missing_bios(EsTexts lines, void* context, void (*addSystem)(void* context, EsText name), void (*addFile)(void* context, const EsMissingBios* file));
	void es_missing_bios_sum(EsText md5, void* out, EsAppend append);   // follows the status

	// content: the one of the file of the favorite songs
	void es_favorite_songs(EsText content, void* context, void (*add)(void* context, EsText path, EsText name));
	// Gives the new content. False if the song already is as asked: nothing is given
	bool es_favorite_songs_change(EsText content, EsText path, EsText name, bool isFavorite, void* out, EsAppend append);
	void es_songs_order(EsTexts names, void* context, void (*add)(void* context, size_t place));
	void es_song_name(EsText path, void* out, EsAppend append);
	bool es_favorite_has(EsTexts paths, EsText path);
	// The BIOS page (es-utils/src/missing_bios.rs)
	bool es_missing_bios_page_group(EsText biosName, EsTexts knownNames, EsTexts knownFullNames, bool onlyInstalled, void* out, EsAppend append);
	EsText es_missing_bios_file_icon(EsText status);
	EsRowLabel es_missing_bios_empty_label();
	EsRowLabel es_missing_bios_none_found_label();
	struct EsMissingBiosPlacement
	{
		float width;
		float height;
		float x;
		float y;
	};
	struct EsMissingBiosRows
	{
		float row0;
		float row1;
		float row3;
	};
	EsMissingBiosPlacement es_missing_bios_placement(float screenWidth, float screenHeight, bool fullScreen);
	EsMissingBiosRows es_missing_bios_rows(float sizeHeight, float screenHeight, float titleHeight, bool hasTabs, float buttonsHeight);
	enum class EsMissingBiosKey : uint8_t
	{
		None,
		Close,
		Refresh,
	};
	EsMissingBiosKey es_missing_bios_key(bool isDown, bool back, bool start);

}

#endif   // ES_RUST_SMALL_LISTS_H
