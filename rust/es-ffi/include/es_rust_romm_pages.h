#pragma once
#ifndef ES_RUST_ROMM_PAGES_H
#define ES_RUST_ROMM_PAGES_H

// Part of es_rust.h: what the pages and dialogs of RomM say (es-utils/src/romm_pages.rs).

#include "es_rust_romm_page.h"
#include "es_rust_settings_page.h"

extern "C"
{
	// The texts come in pieces, put end to end
	typedef void (*EsRommSay)(void* context, EsRowLabel piece);
	void es_romm_account_text(bool isPaired, EsText username, void* out, EsRommSay say);
	void es_romm_sync_text(EsText state, void* out, EsRommSay say);
	void es_romm_games_text(size_t count, void* out, EsRommSay say);
	void es_romm_switch_description(size_t count, bool isSmart, void* out, EsRommSay say);
	void es_romm_bios_result(int32_t downloaded, int32_t notAvailable, int32_t failed, void* out, EsRommSay say);
	void es_romm_bios_all_question(size_t count, void* out, EsRommSay say);
	void es_romm_bios_downloaded_notification(int32_t count, void* out, EsRommSay say);
	void es_romm_bios_progress(EsText file, bool isFirmware, void* out, EsRommSay say);
	void es_romm_save_conflict(EsText gameName, int32_t count, EsText remoteDate, EsText localDate, void* out, EsRommSay say);
	void es_romm_save_error(EsText message, void* out, EsRommSay say);
	void es_romm_connection_text(bool reachable, EsText version, bool supportsPairing, EsText error, void* out, EsRommSay say);
	void es_romm_pairing_waiting(EsText url, void* out, EsRommSay say);
	void es_romm_pairing_failed(EsText error, void* out, EsRommSay say);
	bool es_romm_pairing_failure(EsRommPairing pairing, EsText error, void* out, EsRommSay say);
	bool es_romm_server_change_needs_confirm(bool isPaired, bool isSameUrl);
	bool es_romm_media_should_follow(bool isLibrary, bool hasChanged);

	void es_romm_switches_order(EsTexts labels, void* out, void (*add)(void* out, size_t place));
	struct EsRommState
	{
		EsText key;
		bool isOn;
	};
	void es_romm_switches_with_state(EsTexts keys, const EsRommState* states, size_t count, bool wanted, void* out, void (*add)(void* out, EsText key));
	struct EsRommPairingPlacement
	{
		float width;
		float height;
		float x;
		float y;
	};
	struct EsRommPairingRows
	{
		float row0;
		float row2;
		float row3;
	};
	enum class EsRommDownloadResult : uint8_t
	{
		Ok,
		Cancelled,
		Error,
	};
	EsRommPairingPlacement es_romm_pairing_placement(float screenWidth, float screenHeight, bool isSmall);
	EsRommPairingRows es_romm_pairing_rows(float sizeHeight, float titleFontHeight, float messageFontHeight, float buttonsHeight);
	EsRommDownloadResult es_romm_download_result(bool success, bool cancelled);
	bool es_romm_should_clear_token(EsText token, EsText pairedUrl, EsText baseUrl);

}

#endif   // ES_RUST_ROMM_PAGES_H
