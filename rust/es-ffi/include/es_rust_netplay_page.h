#pragma once
#ifndef ES_RUST_NETPLAY_PAGE_H
#define ES_RUST_NETPLAY_PAGE_H

// Part of es_rust.h: what the NetPlay page says and how its choices work (es-utils/src/netplay_page.rs).

#include "es_rust_netplay.h"
#include "es_rust_settings_page.h"

extern "C"
{
	// The texts come in pieces, put end to end
	typedef void (*EsNetplaySay)(void* context, EsRowLabel piece);
	void es_netplay_entry_details(EsText core, EsText version, bool hasFile, EsLobbyFound found, EsText crc, void* out, EsNetplaySay say);
	void es_netplay_entry_user(EsText user, EsText country, EsText frontend, void* out, EsNetplaySay say);
	EsText es_netplay_lock_sign(bool hasPassword, bool hasWatchPassword);   // empty when it has no password

	struct EsNetplayRelayServer
	{
		EsText id;
		EsText address;
	};
	typedef void (*EsAddNetplayRelayServer)(void* out, EsText id, EsText address);
	void es_netplay_relay_servers(EsText xml, void* out, EsAddNetplayRelayServer add);

	struct EsNetplayRelayChoice
	{
		EsRowLabel label;
		EsText value;
		bool selected;
	};
	typedef void (*EsAddNetplayRelayChoice)(void* out, const EsNetplayRelayChoice* choice);
	// True when the custom address is shown under the choices
	bool es_netplay_relay_menu(EsText selected, const EsNetplayRelayServer* servers, size_t count, EsText customAddress, void* out, EsAddNetplayRelayChoice add);

	typedef void (*EsNetplaySetting)(void* out, EsText key, EsText value);
	void es_netplay_relay_change(EsText newRelay, EsText originalCustom, EsText backupCustom, const EsNetplayRelayServer* servers, size_t count, void* out, EsNetplaySetting set);

	// The row to select after the list is filled again. `selected` is SIZE_MAX for a group or nothing
	size_t es_netplay_cursor_after(const size_t* shown, size_t count, size_t selected);
	// The page itself (es-utils/src/netplay_page.rs)
	struct EsNetplayPlacement
	{
		float width;
		float height;
		float x;
		float y;
	};
	struct EsNetplayRows
	{
		float row0;
		float row2;
		float headerTitle;
		float headerSpace;
		float headerSubtitle;
	};
	EsNetplayPlacement es_netplay_page_placement(float screenWidth, float screenHeight, bool fullScreen);
	EsNetplayRows es_netplay_page_rows(float sizeHeight, float screenHeight, float titleHeight, float subtitleHeight, float buttonsHeight);

	// The rows of the lobby and its port (es-utils/src/netplay_page.rs)
	EsText es_netplay_default_port(EsText setting);   // empty when the setting has a port
	void es_netplay_entry_name(EsText lobbyName, bool hasFile, EsText fileName, EsText systemName, void* out, EsAppend append);
	struct EsNetplayEntryLayout
	{
		float rowHeight;
		float imageColWidth;
		float imageOrigin;
		float imagePadding;
		float col1Percent;
		float col3Percent;
		float row0;
		float row1;
		float row2;
	};
	EsNetplayEntryLayout es_netplay_entry_layout(float textHeight, float substringHeight, float detailsHeight, bool hasLock);
}

#endif   // ES_RUST_NETPLAY_PAGE_H
