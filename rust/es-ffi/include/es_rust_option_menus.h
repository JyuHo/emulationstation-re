#pragma once
#ifndef ES_RUST_OPTION_MENUS_H
#define ES_RUST_OPTION_MENUS_H

// Part of es_rust.h: the main menu, the one to quit, and the menus of a game and of a list of games (es-utils/src/option_menus.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	enum class EsOptionMenu : uint8_t
	{
		Game,
		List,
		Main,
		Quit,
	};
	enum EsGameFacts : uint32_t
	{
		ES_GAME_GAME = 1u << 0,
		ES_GAME_FOLDER = 1u << 1,
		ES_GAME_IMAGES = 1u << 2,   // the system is the one of the pictures
		ES_GAME_PLACEHOLDER = 1u << 3,   // not a real game or folder: an empty list, a storage, a folder of a collection
		ES_GAME_COLLECTION = 1u << 4,   // a folder of the custom collections
		ES_GAME_CAN_COLLECT = 1u << 5,   // the game can be put in a collection
		ES_GAME_FULL = 1u << 6,   // the interface is not locked
		ES_GAME_MANUAL = 1u << 7,
		ES_GAME_MAGAZINE = 1u << 8,
		ES_GAME_MAP = 1u << 9,
		ES_GAME_VIDEO = 1u << 10,
		ES_GAME_MEDIAS = 1u << 11,
		ES_GAME_ACHIEVEMENTS = 1u << 12,
		ES_GAME_SAVES = 1u << 13,   // its savestates can be shown
		ES_GAME_NETPLAY = 1u << 14,
		ES_GAME_ALL_GAMES = 1u << 15,   // there is a list of all the games
		ES_GAME_REMOTE = 1u << 16,   // it is only on the RomM server
		ES_GAME_ZAPAROO = 1u << 17,
		ES_GAME_NFC = 1u << 18,
		ES_GAME_KEYS = 1u << 19,   // it has a pad to keyboard profile
		ES_GAME_CAN_MAP = 1u << 20,   // its emulator accepts such a profile
		ES_GAME_ADVANCED = 1u << 21,   // its emulator has options
	};
	enum EsListFacts : uint32_t
	{
		ES_LIST_SEARCH = 1u << 0,   // the list is the result of a search
		ES_LIST_NO_FILTERS = 1u << 1,   // the filters are switched off for good
		ES_LIST_FILTERED = 1u << 2,   // a filter is in use
		ES_LIST_SIMPLE_VIEW = 1u << 3,   // the view knows how to go to a random game
		ES_LIST_CUSTOM = 1u << 4,   // a custom collection. A dynamic one is too
		ES_LIST_DYNAMIC = 1u << 5,   // a collection made by a filter
		ES_LIST_CAN_COLLECT = 1u << 6,   // a dynamic collection can be made of it
		ES_LIST_FULL = 1u << 7,   // the interface is not locked
		ES_LIST_STYLES = 1u << 8,   // the theme has several styles for the lists
		ES_LIST_SYSTEM_OPTIONS = 1u << 9,   // the emulators of the system have options
		ES_LIST_KEYS = 1u << 10,   // the game has a pad to keyboard profile
		ES_LIST_SYSTEM_KEYS = 1u << 11,   // the system has one
	};
	enum EsMainFacts : uint32_t
	{
		ES_MAIN_KODI = 1u << 0,   // Kodi is installed
		ES_MAIN_ACHIEVEMENTS = 1u << 1,   // the player has an account, and wants it here
		ES_MAIN_ONLINE = 1u << 2,   // ES-ONLINE is wanted here
		ES_MAIN_FULL = 1u << 3,   // the interface is not locked
		ES_MAIN_GAME_SETTINGS = 1u << 4,   // the system has settings for the games
		ES_MAIN_EMULATORS = 1u << 5,   // a system has several emulators
		ES_MAIN_THEMES = 1u << 6,   // themes can be downloaded
		ES_MAIN_CAN_UNLOCK = 1u << 7,   // the player may unlock the interface
	};
	enum EsQuitFacts : uint32_t
	{
		ES_QUIT_QUICK = 1u << 0,   // opened from the systems, with more entries
		ES_QUIT_SONG = 1u << 1,   // a song with a name is played
		ES_QUIT_MANUAL = 1u << 2,   // the manual of the machine can be shown
		ES_QUIT_CAN_EXIT = 1u << 3,   // ES is not the whole session
		ES_QUIT_CAN_SUSPEND = 1u << 4,
	};
	enum class EsMenuEntryKind : uint8_t
	{
		Group,
		Entry,
		Page,   // with an arrow
		Own,    // C++ makes the row, or the rows
	};
	enum class EsMenuAction : uint8_t
	{
		Nothing,
		Manual,
		Magazine,
		Map,
		Video,
		Medias,
		Achievements,
		SaveStates,
		Launch,
		Netplay,
		Similar,
		Download,
		Delete,
		WriteTag,
		Collections,
		DeleteCollection,
		Scrape,
		EditKeys,
		ViewKeys,
		ViewSystemKeys,
		Advanced,
		MetaData,
		ResetFilters,
		TextFilter,
		Filters,
		RandomGame,
		Letters,
		Sort,
		CollectionFilters,
		CreateCollection,
		ViewStyle,
		Customize,
		Kodi,
		OnlineAchievements,
		Online,
		GameSettings,
		Interface,
		Controllers,
		ConfigureInput,
		Sound,
		Network,
		Services,
		CollectionSettings,
		EmulatorSettings,
		Scraper,
		Updates,
		EmulatorCatalog,
		System,
		Information,
		Unlock,
		Quit,
		Song,
		Screensaver,
		UserManual,
		Restart,
		Exit,
		Reboot,
		Suspend,
		Shutdown,
		FastShutdown,
	};
	struct EsMenuEntry
	{
		EsMenuEntryKind kind;
		EsMenuAction action;
		EsRowLabel label;
		EsRowLabel about;      // what is written under it
		EsRowLabel question;   // asked before the action
		EsText icon;
	};
	// Gives the entries to show, in their order. "facts": the ones of the menu
	void es_option_menu(EsOptionMenu menu, uint32_t facts, void* context, void (*add)(void* context, const EsMenuEntry* entry));
}

#endif   // ES_RUST_OPTION_MENUS_H
