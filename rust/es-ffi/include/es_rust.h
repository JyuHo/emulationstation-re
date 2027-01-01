#pragma once
#ifndef ES_RUST_H
#define ES_RUST_H

// The Rust code of ES, as C++ sees it. Written by hand: keep it in step with rust/es-ffi/src.
// Only the .cpp files that call these functions include it, and never a header that many files include: each new
// function would rebuild them all. Such a header declares the structures it needs, or includes one of the parts below.

#include "es_rust_achievements.h"
#include "es_rust_achievements_page.h"
#include "es_rust_arguments.h"
#include "es_rust_bars.h"
#include "es_rust_carousel.h"
#include "es_rust_carousel_component.h"
#include "es_rust_choices.h"
#include "es_rust_component.h"
#include "es_rust_details_motion.h"
#include "es_rust_discs.h"
#include "es_rust_features.h"
#include "es_rust_game_details.h"
#include "es_rust_game_list.h"
#include "es_rust_grid.h"
#include "es_rust_http.h"
#include "es_rust_inputs.h"
#include "es_rust_json.h"
#include "es_rust_keyboard.h"
#include "es_rust_led.h"
#include "es_rust_list.h"
#include "es_rust_menu.h"
#include "es_rust_message.h"
#include "es_rust_motion.h"
#include "es_rust_netplay_page.h"
#include "es_rust_notifications.h"
#include "es_rust_online_pages.h"
#include "es_rust_online_versus.h"
#include "es_rust_panel.h"
#include "es_rust_option_menus.h"
#include "es_rust_panel_drawing.h"
#include "es_rust_playlist.h"
#include "es_rust_render.h"
#include "es_rust_render_demo.h"
#include "es_rust_retro_achievements.h"
#include "es_rust_strip.h"
#include "es_rust_systems.h"
#include "es_rust_table.h"
#include "es_rust_sound.h"
#include "es_rust_text.h"
#include "es_rust_text_to_speech.h"
#include "es_rust_theme.h"
#include "es_rust_theme_files.h"
#include "es_rust_tunnel.h"
#include "es_rust_settings_page.h"
#include "es_rust_romm_client.h"
#include "es_rust_romm_page.h"
#include "es_rust_romm_pages.h"
#include "es_rust_small_lists.h"
#include "es_rust_scraper.h"
#include "es_rust_scraper_key_format.h"
#include "es_rust_scraper_search.h"
#include "es_rust_scripting.h"
#include "es_rust_theme_page.h"
#include "es_rust_typing.h"
#include "es_rust_text_popup.h"
#include "es_rust_tile.h"
#include "es_rust_video.h"
#include "es_rust_views.h"
#include "es_rust_window.h"
#include "es_rust_xml.h"

extern "C"
{
	// Files. The content is empty if the file cannot be read
	void es_file_text(EsText file, void* out, EsAppend append);    // without the mark of UTF-8
	void es_file_lines(EsText file, void* out, EsAppend append);   // gives the lines one by one
	void es_file_bytes(EsText file, void* out, EsAppend append);
	bool es_file_write(EsText file, EsText content);
	bool es_file_crc32(EsText file, uint32_t* crc);   // of the first 64 MB
	struct EsFileInfo
	{
		uint64_t size;
		int64_t changed;
		int64_t modified;
	};
	bool es_file_info(EsText file, EsFileInfo* info);
	void es_size_text(uint64_t size, size_t unit, void* out, EsAppend append);   // unit: 0 for KB, 1 for MB
	uint32_t es_crc32(uint32_t crc, EsText data);

	// Other programs, started without a shell. es_program_run waits for the end, gives the lines that are printed
	// and returns the exit code, or -1
	bool es_program_exists(EsText name);   // in $PATH
	int32_t es_program_run(EsTexts arguments, bool hasErrors, void* out, EsAppend line);

	// ZIP archives. es_zip_open gives null if the file is not one; es_zip_close accepts null
	struct EsZip;
	struct EsZipEntry
	{
		EsText name;
		uint64_t compressedSize;
		uint64_t size;
		uint32_t crc;
	};
	struct EsDosTime
	{
		uint16_t date;
		uint16_t time;
	};
	EsZip* es_zip_open(EsText file);
	void es_zip_close(EsZip* zip);
	void es_zip_entries(const EsZip* zip, void* out, void (*add)(void* out, const EsZipEntry* entry));
	bool es_zip_read(const EsZip* zip, EsText name, void* out, size_t (*write)(void* out, uint64_t place, const void* data, size_t length));
	bool es_zip_extract(const EsZip* zip, EsText name, EsText file, EsDosTime* time);   // time: the one of the entry, in local time
	bool es_gunzip(EsText data, void* out, EsAppend append);

	// The disk, with a cache shared by the threads. useCache is the setting of ES
	struct EsDiskState
	{
		bool exists;
		bool isFolder;
		bool isFile;
		bool isLink;   // only known when the folder was listed
	};
	typedef void (*EsAddItem)(void* out, EsText path, bool isFolder, bool isHidden);
	EsDiskState es_disk_state(EsText path, bool useCache, bool refresh);   // refresh: looks at the disk in any case
	bool es_disk_is_hidden(EsText path);
	void es_disk_forget(EsText path);
	void es_disk_forget_all();
	void es_disk_list(EsText folder, bool useCache, void* out, EsAddItem add);
	void es_disk_walk(EsText folder, bool hidden, bool useCache, void* out, EsAddItem add);

	// Changes of the disk. Nothing to remove or to rename is a success
	bool es_disk_create_folder(EsText path, bool useCache);
	bool es_disk_remove_folder(EsText path, bool useCache);
	bool es_disk_remove(EsText path, bool useCache);
	void es_disk_empty_folder(EsText path, bool useCache);   // the links are removed, but not what they lead to
	void es_disk_remove_all(EsText path, bool useCache);
	bool es_disk_rename(EsText from, EsText to, bool overwrite, bool useCache);
	bool es_disk_copy(EsText from, EsText to, bool useCache);

	bool es_md5_file(const uint8_t* path, size_t length, uint8_t digest[16]);

	enum EsMedia : uint8_t
	{
		ES_MEDIA_OTHER,
		ES_MEDIA_IMAGE,
		ES_MEDIA_SVG,
		ES_MEDIA_VIDEO,
		ES_MEDIA_AUDIO
	};
	EsMedia es_path_media(EsText path);

	// Arguments of a web address
	void es_uri_argument(EsText url, EsText key, void* out, EsAppend append);   // nothing if there is no such argument
	void es_uri_set_argument(EsText url, EsText key, EsText value, void* out, EsAppend append);   // gives the new address

	// Names and controls of arcade games. A path that is empty is not read; es_arcade_close accepts null
	enum EsArcadeFlag : uint8_t
	{
		ES_ARCADE_VERTICAL = 1,
		ES_ARCADE_GUN = 2,
		ES_ARCADE_WHEEL = 4,
		ES_ARCADE_BIOS = 8,
		ES_ARCADE_DEVICE = 16,
		ES_ARCADE_TRACKBALL = 32,
		ES_ARCADE_SPINNER = 64
	};
	struct EsArcade;
	EsArcade* es_arcade_open(EsText roms, EsText games, void* out, void (*error)(void* out, EsText file, EsText error));
	void es_arcade_close(EsArcade* arcade);
	void es_arcade_name(const EsArcade* arcade, EsText rom, void* out, EsAppend append);   // the rom itself if it has no name
	void es_arcade_clone_of(const EsArcade* arcade, EsText rom, void* out, EsAppend append);
	bool es_arcade_has(const EsArcade* arcade, EsText rom, uint8_t flags);   // one of the flags
	bool es_arcade_game_has(const EsArcade* arcade, EsText name, EsText system, bool isArcade, uint8_t flag);

	bool es_xml_describe(EsText xml, void* out, EsAppend append);   // for the parity test

	void es_song_title(EsText file, void* out, EsAppend append);   // title and artist, or the name of the file

	// Languages and region of a game, from the name of its file in small letters. No default values without a system
	void es_language_parse(EsText name, EsText system, bool isArcade, EsText locale, void* region, EsAppend append, void* languages, EsAppend add);
	void es_language_flag(EsText languages, EsText region, EsText locale, void* out, EsAppend append);   // languages: separated by ','

	// Genres of games. es_genres_open gives each genre to `add`, and null if the file is not right; the others accept null
	struct EsGenre
	{
		int32_t id;
		int32_t parentId;   // 0 if it has none
		EsText nameEn;
		EsText nameFr;
		EsText nameDe;
		EsText nameEs;
		EsText namePt;
		EsText nameJa;
	};
	struct EsGenres;
	EsGenres* es_genres_open(EsText file, void* out, void (*add)(void* out, const EsGenre* genre), void* error, EsAppend append);
	void es_genres_close(EsGenres* genres);
	int32_t es_genres_find(const EsGenres* genres, EsText name);   // 0 if it is unknown
	void es_genres_find_all(const EsGenres* genres, EsText names, void* out, EsAppend append);   // gives "1,2"

	// The date of a result, as MetaDataList stores it: DateTime(stringToTime(text, format))
	struct EsScraperDateHost
	{
		void* context;
		void (*date)(void* context, EsText text, EsText format, void* out, EsAppend append, bool* isValid);
	};

	// The fields of a game, as gamelist.xml has them (MetaDataList). The numbers are MetaDataId and MetaDataType.
	// The folder is the one of its system: null while the game has none
	struct EsMetadata;
	struct EsMetadataField
	{
		uint8_t id;
		uint8_t kind;
		bool isStatistic;
		bool isForFolders;
		bool isAttribute;
		EsText key;
		EsText defaultValue;
	};
	struct EsMetadataHost
	{
		EsText home;
		void (*resolve)(EsText path, EsText folder, void* out, EsAppend append);
		bool (*exists)(EsText path);
		int64_t (*time)(EsText text);   // of a local date, or 0
		void (*date)(int64_t time, void* out, EsAppend append);
	};
	bool es_metadata_field(size_t index, EsMetadataField* field);   // in the order of the editor. False after the last one
	int32_t es_metadata_find(EsText key);                           // -1 if there is none
	uint8_t es_metadata_kind(size_t id);
	bool es_metadata_is_path(size_t id);   // whether the field is a path to a media
	EsMetadata* es_metadata_new();
	void es_metadata_close(EsMetadata* game);
	void es_metadata_copy(EsMetadata* game, const EsMetadata* other);
	EsText es_metadata_get(const EsMetadata* game, size_t id);   // valid until the game is changed. A path can be relative
	bool es_metadata_set(EsMetadata* game, size_t id, EsText value, const EsText* folder, EsText home);   // false if it is the same
	bool es_metadata_was_changed(const EsMetadata* game);
	void es_metadata_set_changed(EsMetadata* game, bool wasChanged);
	bool es_metadata_load(EsMetadata* game, const EsXml* document, uint32_t node, EsText folder, bool checksMedias, const EsMetadataHost* host);   // whether its parent changed
	void es_metadata_save(const EsMetadata* game, EsXml* document, uint32_t node, bool keepsDefaults, EsText folder, const EsText* wholeFrom, const EsMetadataHost* host);
	void es_metadata_import(EsMetadata* game, const EsMetadata* source, bool names, bool descriptions, uint64_t skipped, const EsText* folder, const EsText* sourceFolder, const EsMetadataHost* host);
	void es_metadata_set_scraped(EsMetadata* game, EsText scraper, int64_t time);
	int64_t es_metadata_scraped(const EsMetadata* game, EsText scraper);   // 0 if it is not known

	// The page that changes them (es-utils/src/metadata_editor.rs)
	enum EsMetadataEditor : uint8_t
	{
		ES_EDITOR_LINE,
		ES_EDITOR_PARAGRAPH,
		ES_EDITOR_SWITCH,
		ES_EDITOR_STARS,
		ES_EDITOR_DATE,
		ES_EDITOR_ELAPSED,
		ES_EDITOR_TAGS,
		ES_EDITOR_GENRES,
		ES_EDITOR_PICTURE,
		ES_EDITOR_VIDEO,
		ES_EDITOR_DOCUMENT,   // or a picture
		ES_EDITOR_PARENT      // another game of the system
	};
	void es_metadata_rows(bool isFolder, void* context, void (*add)(void* context, uint8_t id, EsMetadataEditor editor));
	bool es_metadata_takes(size_t id, EsText found);   // if the page takes what a scraper found
	void es_metadata_kept(size_t id, EsText shown, const EsMetadataHost* host, void* out, EsAppend append);   // of a value of the page
	bool es_metadata_is_changed(size_t id, EsText stored, EsText shown, const EsMetadataHost* host);

	// What ES changes in the lists of games (Gamelist*.cpp). The list is the element <gameList>
	struct EsGamelistGame
	{
		const EsMetadata* fields;
		EsText path;
		EsText canonical;   // the same without . nor ..
		EsText name;   // the one that it has when the list gives none
		bool isFolder;
	};
	struct EsGamelistGames
	{
		const EsGamelistGame* items;
		size_t count;
	};
	struct EsGamelistHost
	{
		EsMetadataHost fields;
		void (*canonical)(EsText path, EsText folder, void* out, EsAppend append);   // of a path written in the list
		void (*log)(EsText line);
	};
	bool es_gamelist_add(EsXml* document, uint32_t list, const EsGamelistGame* game, EsText folder, const EsText* wholeFrom, const EsMetadataHost* host);   // false if there is only its usual name to write
	size_t es_gamelist_update(EsXml* document, uint32_t list, EsGamelistGames games, EsText folder, const EsGamelistHost* host);   // how many games changed the list
	bool es_gamelist_pack(EsXml* document, uint32_t list, EsTexts files, EsText folder, const EsGamelistHost* host);   // whether the list changed
	bool es_gamelist_clean(EsXml* document, uint32_t list, EsGamelistGames games, EsText folder, const EsGamelistHost* host, void* out, EsAppend keep);   // the same. Gives the path of each game and media in use
	bool es_gamelist_is_media(EsText path, EsText folder);   // whether ES removes this file if no game has it

	// Remote medias and recovery files of a gamelist
	bool es_gamelist_media_is_cached(EsText current, EsText cacheRoot);
	bool es_gamelist_restore_media(EsText current, EsText saved, EsText cacheRoot, void* out, EsAppend append);   // true if the saved value replaces the current one
	void es_gamelist_recovery_folder(EsText dataPath, EsText systemName, void* out, EsAppend append);
	void es_gamelist_recovery_relative(EsText path, EsText root, EsText home, void* out, EsAppend append);
	void es_gamelist_damaged_path(EsText path, void* out, EsAppend append);

	// The order of the games in the lists (FileSorts). The sort is a FileSorts::SortId
	struct EsSortedGame
	{
		const EsMetadata* fields;
		EsText name;
		EsText system;
		EsText created;   // the date of the file, only for its sort
		bool isFolder;
		bool isFavorite;
		int32_t score;   // how far it is from the search
	};
	struct EsSortRules
	{
		bool favoritesFirst;
		bool foldersFirst;
		bool byScore;   // then the sort, always ascending. The other rules do not count
		EsTexts articles;   // the words to ignore at the start of the names
	};
	struct EsSortedGames
	{
		const EsSortedGame* items;
		size_t count;
	};
	void es_game_order(EsSortedGames games, size_t sort, const EsSortRules* rules, uint32_t* places);   // writes as many places as there are games

	// The names of the games in the lists (GameNameFormatter)
	struct EsShownGame
	{
		EsText name;
		const EsMetadata* fields;
		const EsMetadata* source;   // those of the game itself, for one of a collection
		EsText system;
		EsText flag;    // its icon
		EsTexts tags;   // their icons
		uint32_t icons;      // bits: light gun, wheel, trackball, spinner, achievements, saves, manual, not downloaded yet
		int32_t flagSide;    // 1 before the name, 2 after it
		int32_t tagSide;     // 0 before the name, 1 after it
		bool hasSystem;      // the name of the system is shown
		bool hasVersions;
		bool isFavorite;
		bool isFolder;
		bool hasFolderIcon;
	};
	void es_game_shown_name(const EsShownGame* game, size_t sort, EsText unknown, void* out, EsAppend append);   // unknown: this word in the language of the user
	void es_flag_icon(EsText language, void* out, EsAppend append);

	// To jump from a first letter to another in the lists
	void es_letters(EsTexts names, void* out, EsAppend append);             // each one is a text
	int32_t es_letters_find(EsTexts names, EsText letter);                  // the first name with it, or -1
	int32_t es_letters_after(EsTexts letters, EsText name, int32_t by);     // from the letter of the name, or -1

	// The versions of a game, that the lists show as one game (FileDataVersions.cpp and GameVersions.cpp)
	struct EsVersion
	{
		EsText path;
		EsText parent;   // the path that the user or the list of games gives
		EsText cloneOf;   // of an arcade game: its parent, without folder nor extension
		EsText folder;   // of the system of an arcade game
		EsTexts extensions;
	};
	struct EsVersions
	{
		const EsVersion* items;
		size_t count;
	};
	void es_versions_parents(EsVersions games, int64_t* places);   // writes the place of the parent of each game, or -1
	struct EsListedVersion   // the numbers of a game, of the parent of its group, and of the default version
	{
		uintptr_t version;
		uintptr_t parent;
		uintptr_t defaultVersion;
	};
	struct EsListedVersions
	{
		const EsListedVersion* items;
		size_t count;
	};
	void es_versions_hidden(EsListedVersions list, bool isCollection, bool* areHidden);   // writes an answer for each game

	// The filters of the lists of games, and the dynamic collections (FileFilterIndex). A filter is a FilterIndexType
	struct EsFilters;
	enum class EsGameTrait : uint8_t
	{
		Achievements,
		Remote,
		Vertical,
		LightGun,
		Wheel,
		Trackball,
		Spinner,
		AnyMedia
	};
	struct EsFilteredGame
	{
		const EsMetadata* fields;
		EsText name;
		EsText system;
		bool isGame;
		const void* game;   // for the functions
		bool (*has)(const void* game, EsGameTrait what);
		bool (*hasMedia)(const void* game, EsText key);   // whether the file of this field exists
	};
	EsFilters* es_filters_new();
	void es_filters_close(EsFilters* filters);
	bool es_filter_at(size_t index, int32_t* filter);   // in the order of the menu. False after the last one
	void es_filters_values(const EsFilters* filters, int32_t filter, bool onlyChosen, void* out, EsAppend append);
	bool es_filters_is_chosen(const EsFilters* filters, int32_t filter, EsText value);
	bool es_filters_is_active(const EsFilters* filters, int32_t filter);
	void es_filters_choose(EsFilters* filters, int32_t filter, EsTexts values);   // active if there are values, even unknown ones
	EsText es_filters_text(const EsFilters* filters);                             // valid until it is changed
	void es_filters_set_text(EsFilters* filters, EsText text, bool byRelevance);
	bool es_filters_is_by_relevance(const EsFilters* filters);
	bool es_filters_is_filtered(const EsFilters* filters);
	void es_filters_clear(EsFilters* filters);   // the known values and the systems stay
	void es_filters_reset(EsFilters* filters, EsTexts tags, bool hasDownloads);   // forgets the games too
	void es_filters_import(EsFilters* filters, const EsFilters* other);           // adds the known values
	void es_filters_copy(EsFilters* filters, const EsFilters* other);             // all but the systems
	bool es_filters_has_system(const EsFilters* filters, EsText system);          // all of them if none is chosen
	void es_filters_choose_system(EsFilters* filters, EsText system, bool isChosen);
	void es_filters_clear_systems(EsFilters* filters);
	void es_filters_index(EsFilters* filters, const EsMetadata* game, const EsGenres* genres, bool isRemoved);
	int32_t es_filters_score(const EsFilters* filters, const EsFilteredGame* game, const EsGenres* genres, bool hasPinyin);   // 0 if it is hidden
	void es_filters_load(EsFilters* filters, const EsXml* document, uint32_t node, const EsGenres* genres);
	void es_filters_save(const EsFilters* filters, EsXml* document, uint32_t node, void (*genreName)(EsText id, void* out, EsAppend append));

	// Replaces a file once the new one is complete. Gives 0, or the errno of what failed.
	int es_file_replace(EsText path, EsText content);

	// INI files, for es-launcher. The texts that a file gives are valid until it is changed.
	struct EsIni;

	EsIni* es_ini_parse(EsText text);
	void es_ini_close(EsIni* ini);
	bool es_ini_get(const EsIni* ini, EsText section, EsText key, EsText* value);
	bool es_ini_has_section(const EsIni* ini, EsText section);
	void es_ini_entries(const EsIni* ini, EsText section, void* out, EsAppend append);   // a key, its value, the next key...
	void es_ini_set(EsIni* ini, EsText section, EsText key, EsText value);
	void es_ini_add_section(EsIni* ini, EsText section);
	void es_ini_remove(EsIni* ini, EsText section, EsText key);
	void es_ini_remove_section(EsIni* ini, EsText section);
	void es_ini_set_separator(EsIni* ini, EsText separator);
	void es_ini_to_text(const EsIni* ini, void* out, EsAppend append);

	// YAML files, for es-launcher. A path is the names of the maps one in the other, then the key.
	struct EsYaml;

	EsYaml* es_yaml_parse(EsText text);
	void es_yaml_close(EsYaml* yaml);
	bool es_yaml_get(const EsYaml* yaml, EsTexts path, void* out, EsAppend append);
	void es_yaml_keys(const EsYaml* yaml, EsTexts path, void* out, EsAppend append);   // each one is a text
	void es_yaml_set_raw(EsYaml* yaml, EsTexts path, EsText raw);
	void es_yaml_add_map(EsYaml* yaml, EsTexts path);
	void es_yaml_remove(EsYaml* yaml, EsTexts path);
	void es_yaml_quote(EsText text, void* out, EsAppend append);
	void es_yaml_to_text(const EsYaml* yaml, void* out, EsAppend append);

	// The pictures around the games, for es-launcher. They give a path, or false when there is none.
	struct EsDecorationSearch
	{
		EsTexts roots;
		EsText system;
		EsText game;
		EsText choice;
		bool isImage;
		bool isStandalone;
	};

	bool es_decoration_child(EsText folder, EsText name, void* out, EsAppend append);
	bool es_decoration_overlay(EsText folder, EsText name, bool isImage, void* out, EsAppend append);
	bool es_decoration_find(const EsDecorationSearch* search, void* out, EsAppend append);

	// The identifiers of games in the names of their saved states. Nothing is given when a game has none.
	enum EsGameId : int32_t
	{
		ES_GAME_ID_DOLPHIN,
		ES_GAME_ID_PLAYSTATION,
		ES_GAME_ID_PLAYSTATION_2,
		ES_GAME_ID_PSP,
		ES_GAME_ID_NINTENDO_3DS,
	};

	void es_game_id(EsGameId kind, EsText path, void* out, EsAppend append);

	// The names of Nintendo 64 games for Mupen64Plus. It remembers them until their file changes.
	struct EsN64Library;

	enum EsN64Name : int32_t
	{
		ES_N64_NAME_HEADER,
		ES_N64_NAME_GOOD,   // in mupen64plus.ini
		ES_N64_NAME_STATE_PREFIX,
	};

	EsN64Library* es_n64_open();
	void es_n64_close(EsN64Library* library);
	void es_n64_set_folder(EsN64Library* library, EsText folder);
	void es_n64_name(EsN64Library* library, EsN64Name kind, EsText path, void* out, EsAppend append);

	// The EEPROM of the Xbox, for es-launcher
	uint32_t es_xbox_language(EsText language);   // 0 when it is automatic or unknown
	bool es_xbox_set_language(EsText path, EsText language);

	// The numbers of the buttons and axes of a pad, for es-launcher. The codes are those of Linux.
	struct EsCodes
	{
		const int32_t* items;
		size_t count;
	};

	struct EsPadAxis
	{
		int32_t code;
		int32_t minimum;
		int32_t maximum;
		int32_t fuzz;
		int32_t flat;
		int32_t resolution;
	};

	struct EsPadAxes
	{
		const EsPadAxis* items;
		size_t count;
	};

	// Receives a list that is only valid during the call. It must not throw.
	typedef void (*EsAddCodes)(void* out, const int32_t* codes, size_t count);

	// Gives the buttons of SDL, those of udev, the axes of SDL, those of udev, then the hats of SDL
	void es_pad_layout(EsCodes keys, EsPadAxes axes, bool areHatsDigital, void* out, EsAddCodes add);
	int32_t es_pad_convert(int32_t number, EsCodes from, EsCodes to);   // -1 when "to" does not have it

	// The controls of the pads, for es-launcher. The controls are numbered as its PadControl.
	struct EsPadInput
	{
		EsText name;    // in ES
		int32_t kind;   // as InputBinding::Type
		int32_t id;
		int32_t value;
	};

	struct EsPadInputs
	{
		const EsPadInput* items;
		size_t count;
	};

	int32_t es_pad_control(EsText name);          // -1 when the input is not a control
	int32_t es_pad_hotkey(EsPadInputs inputs);   // the one that the hotkey shares, or Guide
	void es_pad_sdl_line(EsText guid, EsText name, EsPadInputs inputs, void* out, EsAppend append);
	void es_pad_guid_without_crc(EsText guid, void* out, EsAppend append);
	// Gives the name, then the value, of each variable that an emulator needs. Reads the environment of ES
	void es_pad_environment(void* out, EsAppend append);

	// The launch of a game, for es-launcher. The texts and lists are only used during the call.
	struct EsLaunchOption
	{
		EsText key;
		EsText value;
	};

	struct EsLaunchOptions
	{
		const EsLaunchOption* items;
		size_t count;
	};

	struct EsLaunchPad
	{
		int32_t player;
		int32_t index;   // for the SDL of the emulator
		EsText guid;
		EsText name;
		EsText device;   // its file in /dev/input
		EsPadInputs inputs;
		bool hasUdev;
		EsPadInputs udev;   // the same ones, as the driver "udev" numbers them
		EsText mapping;   // what SDL knows of the pad, or an empty text
	};

	struct EsLaunchPads
	{
		const EsLaunchPad* items;
		size_t count;
	};

	struct EsInstalledEmulator
	{
		EsText emulator;
		EsTexts arguments;
	};

	struct EsInstalledEmulators
	{
		const EsInstalledEmulator* items;
		size_t count;
	};

	// A game with other players
	struct EsNetplay
	{
		int32_t mode;   // as Netplay::Mode, or -1 for one player
		int32_t port;
		EsText host;
		EsText password;
		EsText session;
		EsText nickname;   // empty for the one of the options
		uint16_t ping;   // between the players of a match, in milliseconds. 0 when nobody has measured it
	};

	// A game with the same settings for everybody
	struct EsLockedGame
	{
		bool isLocked;
		int32_t commandPort;
		EsLaunchOptions options;   // of the core
		EsText folder;   // of its saves
	};

	struct EsLaunch
	{
		EsText emulator;
		EsText core;
		EsText systemName;
		EsText rom;
		EsLaunchOptions game;
		EsLaunchOptions system;
		EsLaunchOptions global;
		EsLaunchPads pads;
		EsText bios;
		EsText saves;
		EsText screenshots;
		EsText cache;
		EsText configs;
		EsTexts decorations;
		EsInstalledEmulators installed;
		int32_t width;
		int32_t height;
		bool isX86_64;
		bool isArm64;
		bool hasSlot;
		int32_t slot;
		EsText state;   // the file of the saved state
		bool isAutomatic;   // the emulator saved it by itself
		bool hasLastSlot;
		int32_t lastSlot;
		EsText cores;   // the folder of those that ES installed
		EsTexts filters;
		EsTexts shaders;
		EsNetplay netplay;
		EsLockedGame challenge;
	};

	enum EsLaunchPart : uint8_t
	{
		ES_LAUNCH_ARGUMENT,
		ES_LAUNCH_BEFORE,   // the program of a command to run before it
		ES_LAUNCH_BEFORE_ARGUMENT,
		ES_LAUNCH_VARIABLE,   // the text is its name
		ES_LAUNCH_FOLDER,
		ES_LAUNCH_OVERLAY,
		ES_LAUNCH_CLOSED_BY_HOTKEY,
		ES_LAUNCH_ERROR,
	};

	// Receives a part of the command, that is only valid during the call. It must not throw.
	typedef void (*EsAddLaunchPart)(void* out, EsLaunchPart part, EsText text, EsText value);

	// The file of a libretro core, the one that a launch would use, from the folder of those of ES. Nothing when there is none.
	// The file of the program that runs Flycast; "installed" is the command of the catalog
	void es_find_flycast(EsTexts installed, void* out, EsAppend append);
	void es_find_core(EsText core, EsText cores, void* out, EsAppend append);
	void es_core_library(EsText core, void* out, EsAppend append);   // the name of its file

	void es_launch_emulators(void* out, EsAppend append);   // the names of those that Rust can start
	// Writes the configuration of the emulator, then gives its command. 0, or the number of an ErrorCode
	int32_t es_launch(const EsLaunch* launch, void* out, EsAddLaunchPart add);
	void es_launch_finish(const EsLaunch* launch);   // when the emulator has stopped

	// The scrapers of Steam and of SteamGridDB
	struct EsIds
	{
		const uint32_t* items;
		size_t count;
	};

	// The texts are only valid during the call that gives the game
	struct EsSteamGame
	{
		uint32_t appId;
		float rating;   // negative when it is not known
		EsText name;
		EsText description;
		EsText developer;
		EsText publisher;
		EsText genre;
		EsText releaseDate;
		EsText players;
		EsText screenshot;
		EsText box;
		EsText logo;
		EsText fanart;
		EsText video;
	};

	// These functions must not throw
	typedef void (*EsAddId)(void* out, uint32_t id);
	typedef void (*EsAddSteamGame)(void* out, const EsSteamGame* game);
	typedef void (*EsAddNamedId)(void* out, int32_t id, EsText name);

	uint32_t es_steam_app_id(EsText stem, EsText content);   // 0 when there is none
	EsText es_steam_language(EsText locale);   // always valid
	bool es_steam_is_same_title(EsText left, EsText right);
	void es_steam_search(EsText json, EsText title, bool keepsOthers, size_t count, void* out, EsAddId add);
	// Gives the ids of a search and the address that describes them. 0 without a search title, 1 without games, 2 with the address
	uint8_t es_steam_search_dependencies(EsText json, EsText title, bool isManual, EsText locale, void* out, EsAddId add, void* urlOut, EsAppend urlAppend);
	void es_steam_items_request(EsIds ids, EsText language, void* out, EsAppend append);
	void es_steam_games(EsText json, EsIds ids, void* out, EsAddSteamGame add);

	// A picture is 0 for a cover, 1 for a logo, 2 for a fan art
	EsText es_steam_grid_key(EsText key);   // a part of the given text
	void es_steam_grid_path(uint8_t picture, EsText game, void* out, EsAppend append);
	void es_steam_grid_image(EsText json, uint8_t picture, void* out, EsAppend append);
	void es_steam_grid_name(EsText json, void* out, EsAppend append);
	void es_steam_grid_search(EsText json, EsText title, bool keepsOthers, size_t count, void* out, EsAddNamedId add);

	struct EsSteamArtwork
	{
		EsText screenshot;
		EsText box;
		EsText logo;
		EsText fanart;
	};
	struct EsSteamArtworkSettings
	{
		EsText imageSource;
		EsText boxSource;
		EsText logoSource;
		bool scrapeFanart;
	};
	// "id" is a MetaDataId
	void es_steam_artwork(const EsSteamArtwork* artwork, const EsSteamArtworkSettings* settings, void* out, void (*add)(void* out, uint8_t id, EsText url, EsText format));

	// "id" is a MetaDataId
	void es_steam_result_fields(const EsSteamGame* game, bool scrapeRatings, const EsGenres* genres, void* out, void (*add)(void* out, uint8_t id, EsText value));
	void es_steam_result_video(EsText video, bool scrapeVideos, void* out, void (*add)(void* out, uint8_t id, EsText url, EsText format));

	// The launcher files and the title of a Steam game
	bool es_steam_launcher_supported(EsText extension);
	uint64_t es_steam_launcher_max_size();
	uint32_t es_steam_launcher_app_id(EsText extension, EsText stem, EsText content);
	bool es_steam_supports_platform(bool hasPc, bool hasMoonlight);
	bool es_steam_uses_items_dependency(EsText title);
	// Gives the title to search and the app id
	void es_steam_query(EsText nameOverride, EsText stem, EsText gameName, uint32_t appId, uint32_t* outAppId, void* out, EsAppend append);
	void es_steam_search_url(EsText title, void* out, EsAppend append);
	void es_steam_items_url(EsIds ids, EsText locale, void* out, EsAppend append);
	size_t es_steam_search_count(bool isManual);

	struct EsSteamRequestOptions
	{
		bool verifySsl;
		bool acceptCompressed;
	};
	EsSteamRequestOptions es_steam_request_options();

	// The pictures of SteamGridDB
	bool es_steam_grid_available(EsText key);
	bool es_steam_grid_wanted(uint8_t picture, EsText imageSource, EsText thumbSource, EsText logoSrc, bool scrapeFanart);
	void es_steam_grid_authorization(EsText key, void* out, EsAppend append);

	struct EsSteamGridRequestOptions
	{
		bool verifySsl;
		bool acceptCompressed;
		bool quietErrors;
	};
	EsSteamGridRequestOptions es_steam_grid_request_options(bool isProbe);

	enum class EsSteamGridProbeStep : uint8_t
	{
		Wait,
		Accepted,
		Ask,
	};
	enum class EsSteamGridImageStep : uint8_t
	{
		Wait,
		Found,
		Missing,
		Failed,
	};
	enum class EsSteamGridLookup : uint8_t
	{
		None,
		Ask,
		Probe,
	};
	EsSteamGridProbeStep es_steam_grid_probe_step(int32_t status);
	EsSteamGridImageStep es_steam_grid_image_step(int32_t status);
	EsSteamGridLookup es_steam_grid_lookup(uint8_t picture, bool wanted, bool preferred, EsText storeUrl);
	void es_steam_grid_game_url(uint32_t appId, void* out, EsAppend append);
	void es_steam_grid_search_url(EsText title, void* out, EsAppend append);
	void es_steam_grid_images_url(uint8_t picture, EsText reference, void* out, EsAppend append);
	void es_steam_grid_app_reference(uint32_t appId, void* out, EsAppend append);
	EsText es_steam_grid_kept_name(EsText currentName, EsText stem);   // a part of currentName
	size_t es_steam_grid_search_count(bool isManual);
	// Gives the ids and names of SteamGridDB search results: by search or by app reference
	void es_steam_grid_games(EsText json, EsText appReference, EsText title, bool isManual, void* out, void (*add)(void* out, EsText reference, EsText name));
	// Whether a Steam request describes the games from a dependency (a search by name)

	struct EsSteamGridResultMedia
	{
		uint8_t id;   // a MetaDataId
		EsText url;
		EsText format;
	};
	struct EsSteamGridResult
	{
		bool hasName;
		EsText name;
		EsText keptName;
		const EsSteamGridResultMedia* medias;
		size_t mediaCount;
	};
	// Fills a result of SteamGridDB from its game and pictures. False when it has no media
	bool es_steam_grid_result(EsText gameName, EsText currentName, EsText stem, const EsSteamArtwork* artwork, const EsSteamArtworkSettings* settings, void* out, void (*add)(void* out, const EsSteamGridResult* result));
	void es_steam_grid_wanted_lookups(EsTexts references, const EsSteamArtworkSettings* settings, void* out, void (*add)(void* out, size_t game, uint8_t picture, EsText reference));
	void es_steam_grid_store_lookups(EsIds ids, const EsSteamArtwork* artworks, size_t count, const EsSteamArtworkSettings* settings, bool preferred, void* out,
		void (*add)(void* out, size_t game, uint8_t picture, EsSteamGridLookup lookup, EsText reference, EsText url));

	// The scraper of TheGamesDB
	struct EsGamesDbNames;

	// The texts are only valid during the call that gives the game
	struct EsGamesDbGame
	{
		int32_t id;
		EsText name;
		EsText description;
		EsText releaseDate;   // YYYY-MM-DD
		EsText developer;
		EsText publisher;
		EsText genre;
		EsText players;
		EsText boxart;
	};

	// These functions must not throw
	typedef void (*EsAddGamesDbGame)(void* out, const EsGamesDbGame* game);
	typedef void (*EsAddPicture)(void* out, EsText type, EsText url);

	EsGamesDbNames* es_games_db_names_new();
	void es_games_db_names_close(EsGamesDbNames* names);
	// 0 for the developers, 1 for the publishers, 2 for the genres. If it fails, "append" receives why
	bool es_games_db_names_read(EsGamesDbNames* names, uint8_t kind, EsText json, void* error, EsAppend append);
	bool es_games_db_names_is_complete(const EsGamesDbNames* names);
	// 0: right, 1: cannot be read ("append" receives why), 2: no games, 3: no covers
	uint8_t es_games_db_check(EsText json, void* error, EsAppend append);
	// "append" receives why the site refuses to answer, if it does: a text that ES translates, or what the site says
	void es_games_db_refusal(EsText json, void* out, EsAppend append);
	void es_games_db_ids(EsText json, void* out, EsAddCodes add);
	void es_games_db_games(EsText json, const EsGamesDbNames* names, void* out, EsAddGamesDbGame add);
	void es_games_db_images(EsText json, int32_t id, void* out, EsAddPicture add);

	struct EsGamesDbMedia
	{
		EsText kind;
		EsText url;
	};
	struct EsGamesDbMediaSettings
	{
		EsText imageSource;
		EsText thumbSource;
		EsText logoSource;
		bool scrapeTitleShot;
		bool scrapeFanart;
		bool scrapeBoxBack;
	};

	void es_games_db_resources_dir(EsText cache, void* out, EsAppend append);
	void es_games_db_resource_url(EsText endpoint, EsText apiKey, void* out, EsAppend append);
	void es_games_db_images_url(EsText apiKey, int32_t id, void* out, EsAppend append);
	// Returns whether the search asks for a game by its number. cleanName is only used when nameOverride is empty
	bool es_games_db_search_request(EsText apiKey, EsText nameOverride, EsText cleanName, EsTexts platforms, void* out, EsAppend append);
	void es_games_db_dependencies(EsText json, EsText apiKey, void* out, void (*add)(void* out, EsText id, EsText url));

	struct EsGamesDbResource
	{
		uint8_t kind;
		EsText file;
		EsText endpoint;
	};
	bool es_games_db_resource(size_t index, EsGamesDbResource* resource);   // false after the last one
	int32_t es_games_db_resource_wait_iterations();
	int32_t es_games_db_resource_poll_ms();
	// Fills a result from its game. False when it has no description and no media and is left out. "id" is a MetaDataId
	bool es_games_db_result(const EsGamesDbGame* game, const EsGamesDbMedia* medias, size_t count, const EsGamesDbMediaSettings* settings, const EsGenres* genres, const EsScraperDateHost* dateHost, void* out,
		void (*addField)(void* out, uint8_t id, EsText value), void (*addMedia)(void* out, uint8_t id, EsText url));

	// The scraper of HfsDB. The texts are only valid during the call that gives the game
	struct EsHfsDbGame
	{
		int32_t system;   // negative when it is not known
		EsText name;
		EsText description;
		EsText developer;
		EsText publisher;
		EsText genre;
		EsText players;
		EsText releaseDates[4];   // world, United States, Europe, Japan: YYYY-MM-DDTHH:MM:SS
		EsText medias[10];        // in the order of HfsDB::Media
	};

	typedef void (*EsAddHfsDbGame)(void* out, const EsHfsDbGame* game);   // must not throw

	void es_hfs_db_token(EsText json, void* out, EsAppend append);
	// 0: right, 1: cannot be read ("append" receives why), 2: no games, 3: wrong games
	uint8_t es_hfs_db_check(EsText json, void* error, EsAppend append);
	void es_hfs_db_games(EsText json, EsText language, bool stopsAfterFirst, void* out, EsAddHfsDbGame add);

	struct EsHfsDbMediaSettings
	{
		EsText imageSource;
		EsText thumbSource;
		EsText logoSource;
		bool scrapeTitleShot;
		bool scrapeVideos;
		bool scrapeManual;
		bool scrapeFanart;
		bool scrapeBoxBack;
	};
	// "medias" are the 10 addresses of EsHfsDbGame, "id" is a MetaDataId
	void es_hfs_db_result_media(const EsText* medias, size_t count, const EsHfsDbMediaSettings* settings, void* out, void (*add)(void* out, uint8_t id, EsText url, EsText format));

	// Gives the address, the body and the Authorization header of the token request. False when the login is wrong
	bool es_hfs_db_token_request(EsText login, void* out, void (*give)(void* out, EsText url, EsText body, EsText authorization));
	void es_hfs_db_search_urls(EsText nameOverride, EsText stem, EsTexts platforms, bool isArcade, void* out, void (*add)(void* out, EsText url));
	void es_hfs_db_language(EsText locale, void* out, EsAppend append);
	bool es_hfs_db_stops_after_first(EsText url);
	void es_hfs_db_authorization(EsText token, void* out, EsAppend append);
	int32_t es_hfs_db_media_index(EsText source);   // -1 when the source is unknown
	// Fills the fields and medias of a result. False when an arcade game belongs to a home computer and is left out
	bool es_hfs_db_result(const EsHfsDbGame* game, bool arcadeGame, const EsHfsDbMediaSettings* settings, const EsScraperDateHost* dateHost, void* out,
		void (*addField)(void* out, uint8_t id, EsText value), void (*addMedia)(void* out, uint8_t id, EsText url, EsText format));

	// The scraper of ArcadeDB. The texts are only valid during the call that gives the game
	struct EsArcadeDbGame
	{
		EsText name;
		EsText description;
		EsText year;
		EsText manufacturer;
		EsText genre;
		EsText players;
		EsText medias[5];   // in the order of ArcadeDB::Media
	};

	typedef void (*EsAddArcadeDbGame)(void* out, const EsArcadeDbGame* game);   // must not throw

	// 0: right, 1: cannot be read ("append" receives why), 2: too old, 3: no games
	uint8_t es_arcade_db_check(EsText json, void* error, EsAppend append);
	void es_arcade_db_games(EsText json, bool prefersShortNames, void* out, EsAddArcadeDbGame add);
	bool es_arcade_db_supports_platform(bool hasSystem, EsText systemName, bool hasArcade, bool hasNeogeo, bool hasLcdGames);

	struct EsArcadeDbMediaSettings
	{
		EsText imageSource;
		EsText thumbSource;
		EsText logoSource;
		bool scrapeTitleShot;
		bool scrapeVideos;
	};
	// "medias" are the 5 addresses of EsArcadeDbGame, "id" is a MetaDataId
	void es_arcade_db_result_media(const EsText* medias, size_t count, const EsArcadeDbMediaSettings* settings, void* out, void (*add)(void* out, uint8_t id, EsText url, EsText format));

	void es_arcade_db_search_url(EsText nameOverride, EsText stem, void* out, EsAppend append);
	int32_t es_arcade_db_media_index(EsText source);   // -1 when the source is unknown
	// Fills the fields and medias of a result
	void es_arcade_db_result(const EsArcadeDbGame* game, const EsArcadeDbMediaSettings* settings, const EsGenres* genres, const EsScraperDateHost* dateHost, void* out,
		void (*addField)(void* out, uint8_t id, EsText value), void (*addMedia)(void* out, uint8_t id, EsText url, EsText format));

	// What an answer of ScreenScraper is
	enum class EsScreenScraperResponseKind : uint8_t
	{
		Empty,
		Html,
		Content,
	};
	EsScreenScraperResponseKind es_screen_scraper_response_kind(EsText response);

	// The scraper of ScreenScraper. The texts are only valid during the call that gives the game
	struct EsScreenScraperSearch
	{
		EsText fileLanguages;   // separated by ","
		EsText fileRegion;
		EsText locale;    // fr_FR
		EsText region;    // the one that the player chose for the medias, or nothing
		EsTexts sources;   // the names of the medias in the settings
		const EsGenres* genres;   // can be null
		bool fast;
	};

	struct EsScreenScraperMedia
	{
		size_t source;   // its place in the list of the search
		EsText url;
		EsText extension;   // with its dot, or empty
	};

	struct EsScreenScraperMedias
	{
		const EsScreenScraperMedia* items;
		size_t count;
	};

	struct EsScreenScraperGame
	{
		EsText id;
		EsText name;
		EsText description;
		EsText genre;
		EsText genreIds;   // separated by ","
		EsText family;
		EsText releaseDate;   // YYYY-MM-DD or YYYY
		EsText developer;
		EsText publisher;
		EsText players;
		EsText keys;   // a .p2k file
		EsScreenScraperMedias medias;
		int32_t system;   // negative when it is not known
		int32_t note;     // up to 20
		bool hasNote;
		bool forAdults;
	};

	typedef void (*EsAddScreenScraperGame)(void* out, const EsScreenScraperGame* game);   // must not throw

	// 0: right, 1: cannot be read ("append" receives why), 2: too many requests
	uint8_t es_screen_scraper_games(EsText xml, const EsScreenScraperSearch* search, void* out, EsAddScreenScraperGame add, void* error, EsAppend append);
	int32_t es_screen_scraper_threads(EsText xml);   // how many requests at the same time, 0 if it is not known

	struct EsScreenScraperMediaSettings
	{
		EsText imageSource;
		EsText thumbSource;
		EsText logoSource;
		bool scrapeVideos;
		bool scrapeFanart;
		bool scrapeBoxBack;
		bool scrapeManual;
		bool scrapeMap;
		bool scrapeTitleShot;
		bool scrapeBezel;
	};
	// "id" is a MetaDataId, "source" the name of the media in the settings
	void es_screen_scraper_medias(const EsScreenScraperMediaSettings* settings, void* out, void (*add)(void* out, uint8_t id, EsText source));
	void es_screen_scraper_rating(bool scrapeRatings, bool hasNote, int32_t note, void* out, EsAppend append);

	void es_screen_scraper_game_search_url(EsText devLogin, EsText softName, EsText gameName, bool isSearch, EsText user, EsText password, void* out, EsAppend append);
	void es_screen_scraper_user_info_url(EsText devLogin, EsText softName, EsText user, EsText password, void* out, EsAppend append);
	void es_screen_scraper_search_name(EsText name, void* out, EsAppend append);
	bool es_screen_scraper_uses_stored_md5(uint64_t length);
	bool es_screen_scraper_hashes_file(uint64_t length);
	void es_screen_scraper_hash_query(EsText md5, EsText crc, void* out, EsAppend append);
	void es_screen_scraper_romtaille_suffix(uint64_t length, void* out, EsAppend append);
	void es_screen_scraper_platform_suffix(uint16_t id, void* out, EsAppend append);
	void es_screen_scraper_file_url(EsText devLogin, EsText softName, EsText displayName, EsText fileName, bool isDirectory, EsText user, EsText password, void* out, EsAppend append);
	void es_screen_scraper_override_search_url(EsText devLogin, EsText softName, EsText nameOverride, EsText user, EsText password, void* out, EsAppend append);
	// Adds the hash and the size of a file to its search address. True when md5Out received a new MD5
	bool es_screen_scraper_file_query(EsText basePath, EsText fullPath, EsText md5, EsText crc, void* host,
		uint64_t (*fileSize)(void* host, EsText path), bool (*hasContentFiles)(void* host), bool (*firstContentFile)(void* host, void* out, EsAppend append),
		bool (*extractArchives)(void* host), void (*hashFile)(void* host, EsText path, bool extractArchives, void* out, EsAppend append),
		void* queryOut, EsAppend queryAppend, void* md5Out, EsAppend md5Append);
	void es_screen_scraper_platform_requests(EsText basePath, EsTexts platformNumbers, void* urlOut, void (*addUrl)(void* out, EsText url), void* warnOut, void (*warn)(void* out, size_t index));
	int32_t es_screen_scraper_usable_threads(EsText xml);
	void es_screen_scraper_thread_error(EsText message, void* out, EsAppend append);
	struct EsScreenScraperResultSettings
	{
		bool scrapeRatings;
		bool scrapePadToKey;
	};
	// Fills a result from its game, "medias" are the source indices, "id" is a MetaDataId
	void es_screen_scraper_result(const EsScreenScraperGame* game, const uint8_t* mediaIds, size_t mediaCount, const EsScreenScraperResultSettings* settings, EsText arcadeFullName, const EsGenres* genres, const EsScraperDateHost* dateHost, void* out,
		void (*addField)(void* out, uint8_t id, EsText value), void (*addMedia)(void* out, uint8_t id, EsText url, EsText format), void (*setP2k)(void* out, EsText text));

	// The scraper of IGDB. The texts are only valid during the call that gives the game
	struct EsIgdbGame
	{
		EsText name;
		EsText description;
		EsText developer;
		EsText publisher;
		EsText cover;
		EsText screenshot;
		EsText fanart;
	};

	typedef void (*EsAddIgdbGame)(void* out, const EsIgdbGame* game);   // must not throw

	void es_igdb_token(EsText json, void* out, EsAppend append);
	// 0: right, 1: cannot be read ("append" receives why), 2: no games
	uint8_t es_igdb_check(EsText json, void* error, EsAppend append);
	void es_igdb_games(EsText json, void* out, EsAddIgdbGame add);

	// "id" is a MetaDataId
	void es_igdb_result_fields(const EsIgdbGame* game, void* out, void (*add)(void* out, uint8_t id, EsText value));
	void es_igdb_result_media(const EsIgdbGame* game, bool scrapeFanart, void* out, void (*add)(void* out, uint8_t id, EsText url));

	void es_igdb_token_headers(void* out, void (*add)(void* out, EsText header));
	void es_igdb_request_headers(EsText clientId, EsText token, void* out, void (*add)(void* out, EsText header));
	void es_igdb_token_url(void* out, EsAppend append);
	void es_igdb_games_url(void* out, EsAppend append);
	bool es_igdb_token_request(EsText clientId, EsText secret, void* out, EsAppend append);
	void es_igdb_search_queries(EsText nameOverride, EsText stem, EsTexts platforms, void* out, void (*add)(void* out, EsText query));

	// The hashes of the official games of RetroAchievements, in uppercase, with the numbers of the games
	void es_achievements_hashes(EsText official, EsText library, void* out, EsAddNamedId add);

	// The synchronization with RomM
	void es_romm_server(EsText url, void* out, EsAppend append);
	void es_romm_resource(EsText url, void* out, EsAppend append);   // nothing if it is not on the server
	EsText es_romm_resource_key(EsText url);   // a part of the address
	void es_romm_escape(EsText text, void* out, EsAppend append);
	// The fields of the answers of RomM: a missing field or another type gives the default
	void es_romm_json_str(const EsJson* json, size_t node, EsText key, void* out, EsAppend append);
	int64_t es_romm_json_integer(const EsJson* json, size_t node, EsText key, int64_t def);
	int32_t es_romm_json_small_integer(const EsJson* json, size_t node, EsText key, int32_t def);
	double es_romm_json_number(const EsJson* json, size_t node, EsText key, double def);
	bool es_romm_json_boolean(const EsJson* json, size_t node, EsText key, bool def);
	void es_romm_json_join(const EsJson* json, size_t node, EsText key, EsText separator, void* out, EsAppend append);
	void es_romm_json_first(const EsJson* json, size_t node, EsText key, void* out, EsAppend append);
	int64_t es_romm_seconds(EsText date);   // since 1970, or -1
	struct EsRommServerPlatform
	{
		int32_t id;
		int64_t romCount;
		EsText slug;
		EsText system;   // empty when no system of ES matches
	};
	void es_romm_server_platforms(const EsJson* platforms, size_t platformsNode, const EsJson* config, size_t configNode, EsTexts systems, void* out, void (*add)(void* out, const EsRommServerPlatform* platform));

	// Settings of RomM
	struct EsRommSettingsHost
	{
		void (*get)(EsText name, void* out, EsAppend append);
		bool (*getBool)(EsText name);
	};
	int32_t es_romm_image_media(EsText image);   // the index of the media, or -1 when automatic
	bool es_romm_fetches_from_library(EsText image, uint8_t media, EsTexts keys);
	bool es_romm_fetches_with_rom(EsText image, uint8_t media, EsTexts syncKeys, EsTexts withRomKeys);
	bool es_romm_has_scope(EsText scopes, EsText scope);
	bool es_romm_is_paired(EsText token, EsText pairedUrl, EsText baseUrl);
	void es_romm_server_cache_name(EsText url, void* out, EsAppend append);
	void es_romm_join_list(EsTexts items, void* out, EsAppend append);
	void es_romm_client_device_id(void* out, EsAppend append);
	void es_romm_trimmed_list(EsText settings, void* out, EsAppend add);
	void es_romm_config_media(const EsRommSettingsHost* host, void* out, void (*add)(void* out, bool withRom, EsText key));

	struct EsRommCredentials
	{
		EsText server;
		EsText token;
		EsText tokenExpiresAt;
		EsText username;
		EsText deviceId;
		EsText clientDeviceId;
		EsText scopes;
	};

	bool es_romm_credentials_read(EsText text, void* out, void (*set)(void* out, const EsRommCredentials* credentials));
	void es_romm_credentials_write(EsText server, EsText token, EsText tokenExpiresAt, EsText username, EsText deviceId, EsText clientDeviceId, EsText scopes, void* out, EsAppend append);

	// The requests and files of the downloads
	void es_romm_content_request(int32_t rom, EsText file, int32_t fileId, void* out, EsAppend append);
	void es_romm_firmware_request(int32_t id, EsText file, void* out, EsAppend append);
	void es_romm_save_content_request(int64_t save, EsText device, int64_t session, void* out, EsAppend append);
	void es_romm_save_upload_request(int32_t rom, EsText emulator, EsText slot, EsText hash, EsText device, int64_t session, bool overwrite, void* out, EsAppend append);
	void es_romm_stored_media_request(const int32_t* ids, size_t count, void* out, EsAppend append);
	void es_romm_library_page_request(int32_t platform, int32_t limit, int32_t offset, void* out, EsAppend append);
	void es_romm_switch_update_dir(EsText path, void* out, EsAppend append);
	void es_romm_media_path(EsText url, void* out, EsAppend append);
	// Each entry is given to add, which copies it
	void es_romm_playlist_entries(EsText text, EsText folder, EsText ownPlaylist, void* out, void (*add)(void* out, EsText entry));
	void es_romm_playlist_text(EsTexts entries, void* out, EsAppend append);
	void es_romm_media_suffix_name(EsText target, EsText suffix, EsText extension, void* out, EsAppend append);
	// The choices and paths of the downloads of games and their medias
	uint8_t es_romm_download_kind(EsText kind, bool hasPackages);
	uint8_t es_romm_download_error(bool cancelled, bool unauthorized);   // 0 cancelled, 1 refused, 2 failed
	int32_t es_romm_download_progress(int64_t done, int64_t total);
	struct EsRommFetchMedia
	{
		int32_t media;
		EsText directory;
		EsText file;
		EsText path;
		bool removeFirst;
	};
	void es_romm_download_fetch_plan(EsTexts directories, EsTexts files, EsTexts urls, const uint8_t* wanted, bool fresh, bool (*exists)(EsText path), void* out, void (*add)(void* out, const EsRommFetchMedia* media));
	void es_romm_parts_target(EsText systemDir, EsText folderName, void* out, EsAppend append);
	void es_romm_parts_staging(EsText target, void* out, EsAppend append);
	uint8_t es_romm_parts_conflict(EsText target, EsText kind, EsText systemDir, EsTexts parts, bool (*exists)(EsText path), void* out, EsAppend append);   // the path of the conflict in out
	bool es_romm_parts_own_playlist(EsText kind, EsTexts parts, void* out, EsAppend append);
	void es_romm_playlist_fallback(EsText folderName, EsTexts discs, void* out, void (*add)(void* out, EsText entry));
	void es_romm_loose_destination(EsText systemDir, EsText partPath, void* out, EsAppend append);
	void es_romm_sheet_tracks(EsText systemDir, EsText sheetName, EsTexts parts, void* out, void (*add)(void* out, EsText path));
	bool es_romm_playlist_folder(EsText gamePath, EsText folderName, void* out, EsAppend append);
	void es_romm_loose_playlist_files(EsText gamePath, EsTexts parts, void* out, void (*add)(void* out, EsText path));
	void es_romm_download_placement_plan(EsTexts directories, EsTexts files, int32_t image, bool (*exists)(EsText path), void* saveContext, void (*saveAsPath)(void* context, int32_t media, EsText extension, void* out, EsAppend append), void* out, void (*add)(void* out, uint8_t kind, int32_t media, EsText cached, EsText target, bool setsMetadata, bool isImage));

	// A game of the server as ES keeps it: Romm::CatalogRecord says more
	struct EsRommPart
	{
		EsText path;
		int64_t size;
		int32_t id;
	};

	struct EsRommParts
	{
		const EsRommPart* items;
		size_t count;
	};

	struct EsRommSlot
	{
		EsText url;
		EsText file;
		int64_t size;
	};

	struct EsRommSlots
	{
		const EsRommSlot* items;
		size_t count;
	};

	struct EsRommRecord
	{
		int32_t game;
		int32_t file;
		int64_t size;
		EsText fileName;
		EsText kind;
		EsText folderName;
		EsText achievementsHash;
		EsText name;
		EsText description;
		EsText releaseDate;
		EsText developer;
		EsText publisher;
		EsText genre;
		EsText players;
		EsText rating;
		int32_t achievements;
		EsRommParts parts;
		EsTexts discs;
		EsRommSlots medias;   // one for each Romm::Media
	};

	enum EsRommShown : uint8_t
	{
		ES_ROMM_HIDDEN,
		ES_ROMM_SHOWN,
		ES_ROMM_UNSUPPORTED,   // the system cannot load its files
	};

	// The files that the server has
	struct EsRommStored
	{
		const void* context;
		bool (*find)(const void* context, EsText path, int64_t* size);   // must not throw
	};

	// "stored" is null if the server does not say it. The texts are only valid during the call of "set", which must not
	// throw. The extensions are in lower case, with their point
	EsRommShown es_romm_record(const EsJson* json, size_t node, EsText system, EsTexts extensions, bool hasPackages, const EsRommStored* stored, void* out, void (*set)(void* out, const EsRommRecord* record));

	// The system of a platform among those of ES, or nothing. "binding" is the platform that the server gives to the folder
	void es_romm_system(EsText platform, EsText folder, EsText binding, EsTexts systems, void* out, EsAppend append);

	// The files that give keys of the keyboard to the buttons of a pad. The texts are only valid during the call
	struct EsKeyMapping
	{
		size_t player;   // from 0
		EsTexts triggers;
		EsText kind;
		EsText mode;
		EsTexts targets;
		EsText description;
	};

	struct EsKeyMappings
	{
		const EsKeyMapping* items;
		size_t count;
	};

	typedef void (*EsAddKeyMapping)(void* out, const EsKeyMapping* mapping);
	size_t es_keyboard_read(EsText text, void* out, EsAddKeyMapping add);   // how many players, 0 if it is not JSON
	size_t es_keyboard_read_old(EsText text, void* out, EsAddKeyMapping add);   // a .p2k file
	void es_keyboard_write(EsKeyMappings mappings, void* out, EsAppend append);
	void es_keyboard_describe(EsText kind, EsTexts targets, void* out, EsAppend append);
	bool es_keyboard_is_valid(EsKeyMappings mappings);

	// The page that changes them (es-utils/src/key_editor.rs). The mappings are those of one player
	struct EsKeyButton   // constants
	{
		EsText name;
		EsText label;   // to translate with the context "joystick". Empty: InputConfig has the name and the picture
		EsText picture;
	};
	struct EsKeyRow
	{
		EsText name;   // what the functions below wait for
		const EsKeyButton* buttons;   // several for a combination
		size_t count;
		ptrdiff_t mapping;   // its place, or -1
	};
	void es_key_rows(EsKeyMappings mappings, bool isEditable, void* context, void (*add)(void* context, const EsKeyRow* row));
	// They give all the mappings of the player after the change. False if nothing is different: nothing is given
	bool es_key_set_keys(EsKeyMappings mappings, EsText name, EsTexts keys, void* out, EsAddKeyMapping add);   // without keys, the mapping goes
	bool es_key_describe(EsKeyMappings mappings, EsText name, EsText description, void* out, EsAddKeyMapping add);
	bool es_key_set_mouse(EsKeyMappings mappings, EsText stick, void* out, EsAddKeyMapping add);   // "joystick1", or nothing

	// What the commands of the system answer
	enum EsServiceList : int32_t
	{
		ES_SERVICE_LINES,
		ES_SERVICE_WIFI_NETWORKS,
		ES_SERVICE_BLUETOOTH_DEVICES,   // the address then the name of each one
		ES_SERVICE_SOUND_OUTPUTS,   // these ones are "code<tab>name"
		ES_SERVICE_SOUND_PROFILES,
		ES_SERVICE_KEYBOARD_LAYOUTS,
		ES_SERVICE_KEYBOARD_LAYOUT_CODES,
		ES_SERVICE_KEYBOARD_VARIANTS,   // name: the layout
		ES_SERVICE_KEYBOARD_VARIANT_CODES
	};

	enum EsServiceValue : int32_t
	{
		ES_SERVICE_FIRST_LINE,
		ES_SERVICE_WIFI_CONNECTED,
		ES_SERVICE_SOUND_CARD,   // name: the output
		ES_SERVICE_SOUND_PROFILE,   // name: the card, or nothing
		ES_SERVICE_KEYBOARD_SETTING   // name: the setting
	};

	void es_service_list(EsServiceList what, EsText text, EsText name, void* out, EsAppend add);
	void es_service_value(EsServiceValue what, EsText text, EsText name, void* out, EsAppend append);

	struct EsBluetoothDevice
	{
		EsText address;
		EsText name;
		EsText icon;
		bool paired;
		bool connected;
	};

	EsBluetoothDevice es_bluetooth_device(EsText text, EsText address, EsText name);   // points into the texts

	// The access to the file manager of the web API. es_http_access gives a HttpFileAccess::Access
	bool es_http_resolve_path(EsText root, EsText relative, bool mustExist, void* out, EsAppend append);
	int32_t es_http_access(EsText address, EsText host, EsText authorization, EsText password);

	// Which emulator and which core start a game, and what they can do. The texts given back are those of the list or
	// the one that was chosen: they are valid as long as them. Empty: none
	struct EsCoreChoice
	{
		EsText name;
		EsText command;   // empty: the one of the emulator
		uint32_t features;   // one bit for each one
		bool has_netplay;
		bool is_default;
	};
	struct EsCoreChoices
	{
		const EsCoreChoice* items;
		size_t count;
	};
	struct EsEmulatorChoice
	{
		EsText name;
		EsText command;   // empty: the one of the system
		uint32_t features;
		EsCoreChoices cores;
	};
	struct EsEmulatorChoices
	{
		const EsEmulatorChoice* items;
		size_t count;
	};
	// What the user chose for a game, unless it is "auto" or gone
	EsText es_game_emulator(EsEmulatorChoices emulators, EsText chosen);
	EsText es_game_core(EsEmulatorChoices emulators, EsText emulator, EsText chosen);
	// What the user chose for a system, or the default one
	EsText es_system_emulator(EsEmulatorChoices emulators, EsText chosen, bool with_default);
	EsText es_system_core(EsEmulatorChoices emulators, EsText chosen_emulator, EsText chosen, bool with_default);
	EsText es_default_emulator(EsEmulatorChoices emulators);
	EsText es_default_core(EsEmulatorChoices emulators, EsText emulator);   // empty emulator: the default one
	EsText es_emulator_command(EsEmulatorChoices emulators, EsText emulator, EsText core);   // empty: the one of the system
	int32_t es_emulator_supports(EsEmulatorChoices emulators, EsText emulator, EsText core, uint32_t features);   // -1: the system does not have it
	bool es_emulator_has_netplay(EsEmulatorChoices emulators, EsText emulator, EsText core);
	bool es_any_core_has_netplay(EsEmulatorChoices emulators);
	bool es_any_core_supports(EsEmulatorChoices emulators, uint32_t features);
	void es_emulators_with(EsEmulatorChoices emulators, uint32_t features, void* out, EsAppend append);   // their names, to show them

	// The files es_features*.cfg: the options of the emulators. The texts are only valid during the call that gives them
	struct EsFeatureChoice
	{
		EsText name;
		EsText value;
	};

	struct EsFeature
	{
		EsText name;
		EsText value;
		EsText description;
		EsText submenu;
		EsText preset;
		EsText presetParameters;
		EsText group;
		EsText requiredSetting;
		const EsFeatureChoice* choices;
		size_t choiceCount;
		int32_t order;
	};

	enum EsFeatureOwner : uint8_t
	{
		ES_FEATURES_SHARED,
		ES_FEATURES_GLOBAL,
		ES_FEATURES_EMULATOR,
		ES_FEATURES_EMULATOR_SYSTEM,   // of the last emulator, as the next ones
		ES_FEATURES_CORE,
		ES_FEATURES_CORE_SYSTEM   // of the last core
	};

	struct EsFeatureSet
	{
		EsText name;
		const EsFeature* features;
		size_t featureCount;
		uint32_t flags;   // EmulatorFeatures::Features
		EsFeatureOwner owner;
	};

	typedef void (*EsAddFeatureSet)(void* out, const EsFeatureSet* set);   // must not throw

	// Both use elements <features>. The first one adds what is in another document
	void es_features_merge(EsXml* document, uint32_t list, const EsXml* other, uint32_t otherList);
	void es_features_read(const EsXml* document, uint32_t list, void* out, EsAddFeatureSet add);

	// The files es_systems*.cfg
	struct EsSystemPaths
	{
		EsText config;   // the folder where ES writes
		EsText mainFile;
		EsText games;   // the folder of the games. Empty if new systems must not have one
		EsTexts roots;   // the folders that can have es_systems_*.cfg files
	};

	// Adds the systems of an element of another document
	void es_systems_merge(EsXml* document, uint32_t systems, const EsXml* other, uint32_t otherSystems);
	// If they fail, "append" receives why
	bool es_systems_install(EsText id, EsTexts systems, EsTexts command, const EsSystemPaths* paths, void* error, EsAppend append);
	bool es_systems_uninstall(EsText id, EsText config, void* error, EsAppend append);

	// The search of games by name: 0 when the name does not answer, else the smallest is the best one
	int32_t es_search_filter(EsText name, EsText filter, bool hasPinyin);
	int32_t es_search_relevance(EsText name, EsText filter);

	// Where the emulators write their saved states. The texts are only valid during the call that gives the layout
	struct EsStateEmulator
	{
		EsText name;
		EsTexts cores;
	};

	struct EsStateSystem
	{
		EsText name;
		EsText defaultEmulator;
		EsText defaultCore;
		const EsStateEmulator* emulators;
		size_t emulatorCount;
	};

	// The texts are the ones of es_savestates.cfg, and the groups the places of the parts of a name
	struct EsStateLayout
	{
		EsText emulator;
		EsText core;
		EsText gameKey;
		EsText directory;
		EsText file;
		EsText image;
		EsText autosaveFile;
		EsText autosaveImage;
		int32_t romGroup;
		int32_t slotGroup;
		int32_t extraGroup;
		int32_t firstSlot;
		bool withoutExtension;
		bool autosave;
		bool incremental;
		bool isRetroArch;
	};

	typedef void (*EsAddStateLayout)(void* out, const EsStateLayout* layout);   // must not throw

	// "file" is null without es_savestates.cfg, and "list" its element <savestates>
	void es_state_layouts(const EsStateSystem* system, const EsXml* file, uint32_t list, void* out, EsAddStateLayout add);
	struct EsStateLayoutFlags
	{
		bool autosave;
		bool incremental;
	};
	void es_state_layouts_builtin(EsText emulator, void* out, EsAddStateLayout add);
	bool es_state_layouts_support(const EsStateLayoutFlags* flags, size_t count, bool incremental);
	bool es_state_repository_enabled(bool hasImageviewer, size_t layoutCount);

	struct EsStateStart
	{
		EsText file;   // the one of the state, or nothing
		EsText emulator;
		EsText core;
		int32_t slot;   // -99: no state, -2: a new game, -1: the automatic state
		int32_t nextSlot;
		bool changesEmulator;   // whether the game must start with "emulator" and "core"
		bool isRetroArch;
		bool canIncrement;   // whether the emulator can use a new slot each time
		bool increments;     // whether the player wants it
		bool usesCurrentSlot;
	};

	// The command of a game, with the options for the state
	void es_state_command(EsText command, const EsStateStart* start, void* out, EsAppend append);

	// The names of the saved states, from the patterns of es_savestates.cfg
	bool es_state_name_read(EsText pattern, EsText name, void* out, EsAppend addPart);   // the whole name comes first
	void es_state_name_game(EsText pattern, EsText game, EsText checksum, void* out, EsAppend append);
	void es_state_name_slot(EsText pattern, int32_t slot, void* out, EsAppend append);   // less than 0: the automatic one

	// The saved states of a game (SaveStateConfig, SaveStateRepository). The patterns of the automatic state are empty
	// if the emulator has none
	struct EsStatePatterns
	{
		EsText file;
		EsText image;
		EsText autosaveFile;
		EsText autosaveImage;
		int32_t romGroup;
		int32_t slotGroup;
		int32_t extraGroup;
	};
	struct EsState
	{
		EsText game;   // how the emulator names it
		EsText extra;
		int32_t slot;   // -1 for the automatic one
		EsText filePattern;   // of its files, where only the slot is left to replace
		EsText imagePattern;
		EsText image;   // the name of its image. Empty if there is none
	};
	struct EsStateSlots
	{
		const int32_t* items;
		size_t count;
	};
	bool es_state_read(const EsStatePatterns* patterns, EsText file, void* out, void (*set)(void* out, const EsState* state));   // false if it is not the file of a state
	int32_t es_state_next_slot(EsStateSlots slots, int32_t first);   // -99 if there are only automatic states
	int32_t es_state_next_free_slot(bool enabled, EsStateSlots slots, int32_t first);   // -99 if disabled or there are only automatic states
	bool es_state_renumber_if(bool enabled, EsStateSlots slots, int32_t first, void* out, void (*change)(void* out, size_t state, int32_t slot));
	bool es_state_screenshot(EsText file, EsText folder, EsText image, void* context, bool (*exists)(void* context, EsText path), void* out, EsAppend append);
	// Gives the states to move so that their slots follow each other, in the order to do it. None replaces another
	void es_state_renumber(EsStateSlots slots, int32_t first, void* out, void (*change)(void* out, size_t state, int32_t slot));

	// The rules of es_savestates.cfg (SaveStateConfig, SaveStateRepository)
	struct EsStateConfigKey
	{
		EsText directory;
		EsText emulator;
		EsText core;
		EsText file;
	};
	enum EsStateGameKey : uint8_t
	{
		ES_STATE_GAME_KEY_FILE,
		ES_STATE_GAME_KEY_DOLPHIN,
		ES_STATE_GAME_KEY_PS2,
		ES_STATE_GAME_KEY_PS1,
		ES_STATE_GAME_KEY_PSP,
		ES_STATE_GAME_KEY_N64_PREFIX,
		ES_STATE_GAME_KEY_N64_NAME,
		ES_STATE_GAME_KEY_3DS
	};
	struct EsStateLayoutName
	{
		EsText emulator;
		EsText core;
	};
	struct EsStateConfigRef
	{
		EsText emulator;
		EsText core;
	};
	// Gives the folder of the states of a layout
	void es_state_directory(EsText directory, EsText system, EsText emulator, EsText core, EsText saves, void* out, EsAppend append);
	bool es_state_is_active(EsText emulator, EsText core, EsText defaultEmulator, EsText defaultCore);
	bool es_state_same(const EsStateConfigKey* a, const EsStateConfigKey* b);
	uint8_t es_state_game_key_kind(EsText gameKey);   // as EsStateGameKey
	// The place of the layout of the automatic state, or -1 when there is none
	int32_t es_state_choose_auto_save(const EsStateLayoutName* layouts, size_t count, EsText emulator, EsText core);
	// The emulator and core of a state, or the current ones when the state has no explicit emulator
	bool es_state_selection_has_explicit(EsText emulator);
	// The results point into the given texts
	EsText es_state_selection_emulator(EsText current, EsStateConfigRef config);
	EsText es_state_selection_core(EsText current, EsStateConfigRef config);

	// The buttons and axes of the pads in ES
	struct EsInput
	{
		int32_t kind;   // as InputType
		int32_t id;
		int32_t value;
	};

	typedef void (*EsAddInput)(void* out, EsText name, EsInput input);

	bool es_input_is(const EsInput* mapped, const EsInput* used);
	void es_inputs_read_sdl(EsText mapping, bool isASouth, void* out, EsAddInput add, EsAppend addUnknown);
	int32_t es_input_axis(int32_t value, int32_t start, int32_t* previous);   // the new direction, or 2 if it is the same

	// A pad that is plugged in, or the one that a player chose
	struct EsPlayerPad
	{
		EsText path;
		EsText name;
		EsText guid;
		int32_t index;   // of SDL. Not used for a choice
	};

	struct EsPlayerPads
	{
		const EsPlayerPad* items;
		size_t count;
	};

	void es_inputs_assign(EsPlayerPads pads, EsPlayerPads choices, int32_t* players);   // the pad of each player, or -1
	void es_inputs_chosen(EsPlayerPads pads, EsPlayerPads choices, int32_t* players);   // only if the player chose it

	float es_component_appearing(float time);   // how far it is, between 0 and 1
	void es_component_growing(const float from[2], const float to[2], const float size[2], float scale, float percent, float out[2]);
	bool es_component_is_of_container(EsText name);   // the property of a component that scrolls is the one of its container

	// A component with values to show
	struct EsNamedComponent
	{
		EsText name;
		EsTexts expressions;
	};
	void es_binding_order(const EsNamedComponent* items, size_t count, size_t* order);   // the ones that others name go first

	// Where things are on the screen. A transform is the 16 numbers of a Transform4x4f, and a place is x, y, width and height
	void es_transform_after(const float transform[16], const float other[16], float out[16]);   // other, then transform
	void es_transform_apply(const float transform[16], const float point[3], float out[3]);
	void es_transform_translate(float transform[16], const float by[3]);
	void es_transform_scale(float transform[16], const float by[3]);
	void es_transform_rotate(float transform[16], float angle, const float axis[3]);
	void es_transform_rotate_z(float transform[16], float angle);
	void es_transform_project(float transform[16], const float limits[6]);   // left, right, bottom, top, near, far
	void es_transform_inverse(const float transform[16], float out[16]);     // not in place
	void es_transform_round(float transform[16]);

	struct EsRect
	{
		int32_t x;
		int32_t y;
		int32_t width;
		int32_t height;
	};

	struct EsScreen
	{
		int32_t window_width;
		int32_t window_height;
		int32_t width;
		int32_t height;
		int32_t offset_x;
		int32_t offset_y;
		int32_t margin_x;
		int32_t margin_y;
		int32_t turns;   // quarters of a turn
	};

	EsRect es_rect_of_component(const float transform[16], float width, float height);
	EsRect es_screen_in_margins(const EsScreen* screen, EsRect rect);
	void es_screen_from_window(const EsScreen* screen, int32_t* x, int32_t* y);

	// The size of the window, from what the user chose: 0 for the others
	struct EsDisplay
	{
		int32_t windowWidth;
		int32_t windowHeight;
		int32_t width;
		int32_t height;
		int32_t offsetX;
		int32_t offsetY;
		int32_t turns;
		bool isWindowed;
	};
	bool es_display_is_maximized(const EsDisplay* chosen);
	EsScreen es_display_first_size(const EsDisplay* chosen, int32_t width, int32_t height);   // those of the desktop
	void es_display_go_to(const EsDisplay* chosen, EsRect monitor, EsScreen* screen, int32_t* x, int32_t* y);
	void es_display_real_size(const EsDisplay* chosen, int32_t width, int32_t height, EsScreen* screen);   // not in a window
	EsText es_screen_shape(int32_t width, int32_t height);   // as "16/9"
	float es_screen_font_scale(float chosen, int32_t width, int32_t height);   // chosen: 0 if the user did not choose

	// The size of the pictures, with the shape of what they show
	struct EsPixels
	{
		int32_t width;
		int32_t height;
	};

	struct EsArea
	{
		float width;
		float height;
	};

	struct EsPictureLimit
	{
		float width;
		float height;
		bool covers;   // the picture covers this size, instead of being whole in it
	};

	EsArea es_picture_fit(EsArea size, EsPictureLimit limit);
	EsPixels es_picture_fit_pixels(EsPixels size, EsPixels limit, bool covers);
	EsPixels es_picture_kept_size(EsPixels size, EsPictureLimit limit, EsPixels screen);   // never larger than the picture and the screen

	// Pixels of 4 bytes
	void es_picture_flip(uint8_t* pixels, size_t width, size_t height);

	struct EsImageCorner
	{
		float place[2];
		float texture[2];
	};
	uint32_t es_color_fade(uint32_t color, float opacity);
	uint32_t es_color_fade_text(uint32_t color, uint8_t opacity);   // with more decimals, as the texts do
	// Components one after another, in a line or in a column
	struct EsStack
	{
		float size[2];
		float separator;
		bool isHorizontal;
		bool isReversed;
		bool isFull;
		int32_t next;
	};
	struct EsStackRoom
	{
		float width;
		bool isLast;
	};
	struct EsStackItem
	{
		float size[2];
		float origin[2];
		float position[2];
		bool isPicture;   // it keeps its shape
	};
	EsStack es_stack_start(const float size[2], float separator, bool isHorizontal, bool isReversed);
	EsStackRoom es_stack_room(const EsStack* stack, float width);   // what is left of a line for a component
	void es_stack_add(EsStack* stack, const EsStackItem* item, const EsStackRoom* room, bool isText, float out[2]);   // gives its place. room: null in a column
	void es_pixels_change(uint8_t* pixels, size_t count, const uint8_t table[256]);
	bool es_is_png(EsText file);
	int32_t es_png_colors(EsText file, uint8_t table[256]);   // 1: to change with the table, 0: right as they are, -1: a table is not enough

	// The BIOS files that miss, in the report of batocera-systems. The texts are only valid during the call
	struct EsRommMissing
	{
		EsText system;
		EsText path;
		EsTexts md5s;   // empty: any file with this name
	};

	struct EsRommFirmware
	{
		EsText system;
		EsText name;
		EsText md5;
	};

	struct EsRommFirmwares
	{
		const EsRommFirmware* items;
		size_t count;
	};

	// A BIOS file of the snapshot kept in the cache of a server (firmware.xml)
	struct EsRommFirmwareRecord
	{
		int32_t id;
		int32_t platformId;
		EsText system;
		EsText fileName;
		EsText md5;
		int64_t size;
	};

	void es_romm_bios_report_for_system(EsTexts lines, EsText system, void* out, void (*add)(void* out, const EsRommMissing* missing));
	struct EsRommFirmwareSource
	{
		int32_t id;
		EsText system;
		EsText name;
		EsText md5;
	};
	struct EsRommBiosPlanCounts
	{
		size_t unavailable;
	};
	void es_romm_bios_download_plan(bool usable, const EsRommFirmwareSource* firmware, size_t firmwareCount, bool onlyMissing, const EsRommMissing* missing, size_t missingCount, EsText biosFolder, bool (*exists)(EsText path), void* out, void (*add)(void* out, uint8_t kind, size_t source, EsText destination, EsText display), EsRommBiosPlanCounts* counts);
	void es_romm_bios_missing_from_snapshot(EsText file, EsText system, EsText biosFolder, bool (*exists)(EsText path), void* out, void (*add)(void* out, const EsRommMissing* missing));
	void es_romm_bios_mark_launch_checked(EsText path);
	bool es_romm_bios_consume_launch_checked(EsText path);
	void es_romm_bios_report(EsTexts lines, void* out, void (*add)(void* out, const EsRommMissing* missing));
	size_t es_romm_bios_find(const EsRommMissing* missing, EsRommFirmwares firmware);   // the count if there is none
	bool es_romm_firmware_write(EsText file, const EsRommFirmwareRecord* firmware, size_t count);
	bool es_romm_firmware_read(EsText file, void* out, void (*add)(void* out, const EsRommFirmwareRecord* firmware));
	void es_romm_bios_destination(EsText path, EsText biosFolder, void* out, EsAppend append);
	void es_romm_bios_missing(const EsRommFirmwareRecord* firmware, size_t count, EsText system, EsText biosFolder, bool (*exists)(EsText path), void* out, void (*add)(void* out, const EsRommMissing* missing));

	// The saves of the games. The texts are only valid during the call
	struct EsRommSaveRule
	{
		EsText folder;
		EsTexts extensions;
		bool isFolder;
	};

	struct EsRommSave
	{
		EsText stem;
		EsTexts extensions;
		bool isFolder;
	};

	void es_romm_save_rule(EsText emulator, EsText system, void* out, void (*set)(void* out, const EsRommSaveRule* rule));
	EsText es_romm_core_name(EsText core);   // the same text or a constant
	void es_romm_state_name(EsText pattern, EsText game, EsText slot, void* out, EsAppend append);
	// The file for a file of the server, or nothing if it has no place
	void es_romm_save_name(const EsRommSave* save, EsText name, bool inArchive, void* out, EsAppend append);
	bool es_romm_save_read(EsText path, void* out, EsAppend append);   // false if it cannot be read to its end
	bool es_romm_save_pack(EsTexts names, EsTexts paths, void* out, EsAppend append);   // false if one cannot be read
	bool es_romm_save_is_foreign_copy(EsText name);
	void es_romm_save_members(EsText root, EsTexts files, void* out, void (*add)(void* out, EsText name, EsText path));
	void es_romm_save_zip_hash(EsTexts names, EsTexts paths, void* out, EsAppend append);
	void es_romm_save_fingerprint(EsText saveHash, EsTexts slots, EsTexts hashes, void* out, EsAppend append);

	// The platforms of the systems are the ones of PlatformIds, and the texts are always valid
	struct EsArcadeSystem
	{
		uint16_t number;   // at ScreenScraper
		EsText shortName;
		EsText name;
	};

	// The systems of es_systems.cfg (SystemDataLoadSystem.cpp). The texts and lists are only valid during the calls of `add`
	struct EsSystem
	{
		EsText name;
		EsText fullName;
		EsText manufacturer;
		int32_t year;
		EsText hardware;
		EsText theme;   // its folder in the theme
		EsText path;   // of the games
		EsText command;
		EsText group;   // the system that shows its games
		EsTexts extensions;   // in lower case
		struct
		{
			const uint32_t* items;   // PlatformIds::PlatformId
			size_t count;
		} platforms;
		EsTexts unknownPlatforms;
	};
	struct EsSystemEmulator
	{
		EsText name;
		EsText command;
		EsTexts incompatibleExtensions;   // in lower case
	};
	struct EsSystemCore
	{
		EsText name;
		EsText command;
		EsTexts incompatibleExtensions;
		bool hasNetplay;
		bool isDefault;
	};
	void es_system_read(const EsXml* document, uint32_t system, void* out, void (*add)(void* out, const EsSystem* system));
	// Each emulator is followed by its cores
	void es_system_emulators(const EsXml* document, uint32_t system, void* out, void (*add)(void* out, const EsSystemEmulator* emulator), void (*addCore)(void* out, const EsSystemCore* core));
	void es_system_full_names(const EsXml* document, uint32_t list, void* out, EsAppend add);
	void es_system_full_names(const EsXml* document, uint32_t list, void* out, EsAppend add);

	// The collections of games (CollectionSystem*.cpp). `kind` is a CollectionSystemType, `arcadeSystem` the one that the
	// collection shows, and `isArcade` tells if the system of the game is an arcade one
	bool es_collection_has(int32_t kind, EsText arcadeSystem, const EsMetadata* fields, bool isArcade, const EsGenres* genres, const void* game, bool (*has)(const void* game, EsGameTrait what));
	void es_collection_genre_name(EsText name, void* out, EsAppend append);   // of the collection of a genre
	void es_collection_new_name(EsText wanted, EsTexts used, void* out, EsAppend append);   // gives a free name
	EsText es_collection_name_of_file(EsText file);   // a part of the name of the file. Empty if it is not a collection
	void es_collection_games(EsText content, void* out, EsAppend append);   // gives each path of the content of a file
	struct EsCollectionSummary
	{
		EsText rating;
		EsText players;
		EsText releaseDate;
		EsText developer;
		EsText genre;
	};
	struct EsCollectionGames
	{
		const EsMetadata* const* items;
		size_t count;
	};
	// What a list shows of a collection, from its first games. `none` and `various` are in the language of the user
	void es_collection_summary(EsCollectionGames games, EsText none, EsText various, void* out, void (*set)(void* out, const EsCollectionSummary* summary));

	// The order of the systems in the menu (CollectionSystemCore.cpp)
	struct EsSortedSystem
	{
		EsText name;
		EsText fullName;
		EsText manufacturer;
		EsText hardware;
		int32_t year;
		bool isCollection;
	};
	struct EsSortedSystems
	{
		const EsSortedSystem* items;
		size_t count;
	};
	// Writes the places of the systems. `sort` is SortSystems of the settings. To call twice: without the automatic
	// collections, that the alphabetic order leaves at the end, then with all the systems
	void es_system_order(EsSortedSystems systems, EsText sort, bool hasManufacturers, bool hasAllSystems, uint32_t* places);

	uint32_t es_platform_from_name(EsText name);
	EsText es_platform_name(uint32_t platform);
	// Commas separate them. Empty if the service, which is a PlatformIds::Service, does not know the platform
	EsText es_platform_numbers(int32_t service, uint32_t platform);
	int32_t es_platform_console(uint32_t platform);   // at RetroAchievements, or 0
	bool es_console_uses_md5(int32_t console);        // of the whole file
	bool es_hfsdb_is_home_system(int32_t system);     // not one of the arcade
	bool es_arcade_system(size_t index, EsArcadeSystem* system);   // false after the last one

	// Which medias stay on the disk. A kind is a Romm::Media, and "image" the one that the lists show, or less than 0
	struct EsRommDisk
	{
		uint64_t total;
		uint64_t available;
	};

	struct EsRommMedia
	{
		EsText name;   // of its file
		int64_t viewed;   // when the player saw the game for the last time, or 0
		int64_t size;     // what the server says, or 0
		int32_t kind;
		int32_t game;
		bool isPinned;
	};

	struct EsRommMedias
	{
		const EsRommMedia* items;
		size_t count;
	};

	struct EsRommCachedMedia
	{
		EsText name;
		uint64_t size;
		int32_t kind;
	};

	struct EsRommCachedMedias
	{
		const EsRommCachedMedia* items;
		size_t count;
	};

	// The places of the medias to download, and of the files to remove
	struct EsRommMediaPlan
	{
		const size_t* downloads;
		size_t downloadCount;
		const size_t* removals;
		size_t removalCount;
		uint64_t usage;
		uint64_t limit;
		uint64_t full;   // the downloads stop there
	};

	int32_t es_romm_media_tier(int32_t kind, int32_t image);
	// The setting is "auto", "unlimited" or a number of megabytes, and "disk" null if it is not known
	uint64_t es_romm_media_limit(EsText setting, const EsRommDisk* disk, uint64_t usage);
	void es_romm_media_plan(EsRommMedias medias, EsRommCachedMedias files, int32_t image, EsText setting, const EsRommDisk* disk, void* out, void (*set)(void* out, const EsRommMediaPlan* plan));

	// Viewing times of the games of the server (viewed.txt)
	void es_romm_viewed_note(int32_t romId, int64_t when);
	int64_t es_romm_viewed_last(int32_t romId);
	void es_romm_viewed_load(EsText file);
	void es_romm_viewed_save();
	void es_romm_media_wanted_types(const uint8_t* wanted, int32_t image, void* out, void (*add)(void* out, int32_t kind));
	void es_romm_media_missing_types(const int32_t* types, size_t count, EsTexts directories, EsTexts files, bool (*exists)(EsText path), void* out, void (*add)(void* out, int32_t kind));

	// Games downloaded from the server (downloaded.txt)
	bool es_romm_downloaded_record(EsText file, EsText path, bool downloaded);
	bool es_romm_downloaded_has(EsText file, EsText path);

	// The play sessions that wait
	struct EsRommSession
	{
		int32_t game;
		int64_t start;   // seconds since 1970
		int64_t end;
	};

	struct EsRommSessions
	{
		const EsRommSession* items;
		size_t count;
	};

	void es_romm_sessions_read(EsText text, void* out, void (*add)(void* out, const EsRommSession* session));
	void es_romm_sessions_write(EsRommSessions sessions, bool asRequest, void* out, EsAppend append);
	void es_romm_sessions_remaining(EsRommSessions sessions, EsRommSessions handled, void* out, void (*add)(void* out, const EsRommSession* session));
	void es_romm_save_session_complete(int32_t completed, int32_t failed, void* out, EsAppend append);
	bool es_romm_session_valid(const EsRommSession* session);
	void es_romm_sessions_queue_read(EsText file, void* out, void (*add)(void* out, const EsRommSession* session));
	void es_romm_sessions_queue_write(EsText file, EsRommSessions sessions);
	void es_romm_sessions_queue_append(EsText file, const EsRommSession* session);
	void es_romm_sessions_queue_remove_handled(EsText file, EsRommSessions handled);
	size_t es_romm_sessions_queue_pending(EsText file);
	size_t es_romm_sessions_batch_end(size_t total, size_t first);
	uint8_t es_romm_sessions_response_status(int32_t status);   // 1 no permission, 2 done, 3 retry later
	struct EsRommSessionCounts
	{
		int64_t created;
		int64_t skipped;
	};
	bool es_romm_sessions_response_counts(EsText body, EsRommSessionCounts* out);
	// The saves: dates, slots, shapes and what the server says of an upload
	void es_romm_utc(int64_t t, void* out, EsAppend append);
	void es_romm_save_battery_slot(void* out, EsAppend append);
	void es_romm_save_state_slot_id(EsText name, void* out, EsAppend append);
	bool es_romm_save_is_battery(EsText slot);
	bool es_romm_save_is_state(EsText slot);
	void es_romm_save_state_slot(EsText slot, void* out, EsAppend append);   // after "state-"
	bool es_romm_save_can_place(EsText slot, bool hasSave, bool hasStates);
	void es_romm_save_battery_name(EsText firstFile, size_t fileCount, bool isFolder, EsText stem, void* out, EsAppend append);
	void es_romm_save_local_shape(size_t fileCount, bool isFolder, void* out, EsAppend append);
	void es_romm_save_download_shape(EsText serverName, bool isFolder, void* out, EsAppend append);
	void es_romm_state_file(EsText directory, EsText filePattern, EsText autoPattern, EsText romName, EsText slot, void* out, EsAppend append);
	void es_romm_state_screenshot(EsText directory, EsText imagePattern, EsText autoImagePattern, EsText filePattern, EsText autoPattern, EsText romName, EsText slot, void* out, EsAppend append);
	uint8_t es_romm_save_upload_result(bool ok, int32_t status);
	uint8_t es_romm_save_upload_followup(uint8_t policy, uint8_t sent, int64_t saveId);
	bool es_romm_save_states_changed(uint8_t step, EsText slot);
	uint8_t es_romm_save_summary_kind(int32_t completed, int32_t failed, size_t conflicts);
	bool es_romm_save_sync_ok(int32_t completed, int32_t failed);
	size_t es_romm_save_pending_conflicts_after(uint8_t policy, size_t previous, size_t conflicts);
	size_t es_romm_state_config_index(EsText emulator, EsText core, size_t count, EsTexts emulators, EsTexts cores);   // the count if none

	// The synchronization of the saves
	struct EsRommLocalSave
	{
		int32_t game;
		EsText file_name;
		EsText slot;
		EsText emulator;
		EsText hash;
		EsText updated_at;
		int64_t size;
	};

	struct EsRommLocalSaves
	{
		const EsRommLocalSave* items;
		size_t count;
	};

	struct EsRommGames
	{
		const int32_t* items;
		size_t count;
	};

	enum EsRommStep : uint8_t
	{
		ES_ROMM_NOTHING,
		ES_ROMM_ARCHIVE,    // no slot: it stays on the server
		ES_ROMM_CONFLICT,   // the user must choose
		ES_ROMM_NO_PLACE,   // the emulator has no place for it
		ES_ROMM_UPLOAD,
		ES_ROMM_NOTHING_TO_UPLOAD,
		ES_ROMM_DOWNLOAD,
		ES_ROMM_DELETE,
		ES_ROMM_UNKNOWN
	};

	// The games and the emulators can be there several times
	void es_romm_sync_request(EsText device, EsRommLocalSaves saves, EsRommGames games, EsTexts emulators, void* out, EsAppend append);
	// policy: as RommSaves::ConflictPolicy. isHere: this device has a save in the slot. hasPlace: the emulator can have one
	EsRommStep es_romm_sync_step(EsText action, EsText slot, uint8_t policy, bool isHere, bool hasPlace);

	// What a synchronization compares and chooses
	struct EsRommSyncSnapshotRecord
	{
		int32_t romId;
		EsText system;
		EsText fileName;
		int32_t inPlaylist;
		EsTexts mediaUrl;   // one for each Romm::Media
		EsTexts mediaFiles;
	};
	struct EsRommSyncChanges
	{
		int32_t added;
		int32_t removed;
		bool mediaChanged;
		bool changed;
		uint8_t notify;   // 0 none, 1 library, 2 collections
	};
	bool es_romm_sync_media_changed(EsTexts urlsA, EsTexts filesA, EsTexts urlsB, EsTexts filesB);
	void es_romm_sync_changes(const EsRommSyncSnapshotRecord* previous, size_t previousCount, const EsRommSyncSnapshotRecord* records, size_t recordsCount, bool collectionsChanged, EsRommSyncChanges* out);
	void es_romm_sync_stale_media(const EsRommSyncSnapshotRecord* previous, size_t previousCount, const EsRommSyncSnapshotRecord* records, size_t recordsCount, EsTexts directories, bool (*isDirectory)(EsText path), void* out, void (*add)(void* out, EsText path));
	void es_romm_sync_candidates(const EsRommSyncSnapshotRecord* records, size_t recordsCount, EsTexts hiddenSystems, EsTexts collectionsKeys, EsText snapshot, void* systemContext, void (*systemPath)(void* context, EsText system, void* out, EsAppend append), bool (*exists)(EsText path), void* out, void (*add)(void* out, int32_t romId, bool pinned));
	void es_romm_sync_stale_snapshots(EsTexts files, EsTexts written, void* out, void (*add)(void* out, EsText path));
	bool es_romm_sync_can_retry(bool ok, bool cancelled, bool unauthorized);
	bool es_romm_sync_page_finished(int32_t count, int64_t total, int32_t offset, int32_t pageSize);
	uint8_t es_romm_stored_media_failure(int32_t status, bool cancelled);

	// The state of the last library synchronization (state.json)
	void es_romm_sync_state_json(EsText server, EsText mapping, int64_t watermark, int32_t games, EsText lastSync, int32_t format, void* out, EsAppend append);

	// The collections of the server. The texts and the list are only valid during the call
	struct EsRommCollection
	{
		EsText key;
		EsText owner;
		EsText name;
		EsText updated;
		EsRommGames games;
		bool isFavorite;
		bool isMine;
	};

	struct EsRommServerFile
	{
		int32_t id;
		int32_t platform;
		EsText name;
		EsText md5;
		int64_t size;
	};

	void es_romm_collections(const EsJson* json, size_t node, bool isSmart, int64_t user, void* out, void (*add)(void* out, const EsRommCollection* collection));   // user: negative if it is not known
	void es_romm_collection_label(EsText name, EsText owner, bool isMine, void* out, EsAppend append);
	void es_romm_collection_file(EsText name, void* out, EsAppend append);   // a name for a file
	void es_romm_collection_free_name(EsText name, const void* context, bool (*isTaken)(const void* context, EsText name), void* out, EsAppend append);   // isTaken must not throw
	void es_romm_server_files(const EsJson* json, size_t node, void* out, void (*add)(void* out, const EsRommServerFile* file));   // its BIOS files

	// The collections snapshot kept in the cache of a server (collections.xml)
	struct EsRommSnapshotGame
	{
		EsText system;
		EsText file;
	};

	struct EsRommSnapshotCollection
	{
		EsText key;
		bool smart;
		bool favorite;
		bool mine;
		EsText owner;
		EsText name;
		EsText updated;
		const EsRommSnapshotGame* games;
		size_t count;
	};

	// Turns the selected collections into the custom collections of ES
	struct EsRommCollectionsHost
	{
		void* context;
		void (*lineOfGame)(void* context, EsText path, void* out, EsAppend append);
		void (*getSetting)(void* context, EsText name, void* out, EsAppend append);
		void (*setSetting)(void* context, EsText name, EsText value);
		void (*saveSettings)(void* context);
		void (*log)(void* context, EsText message);
	};

	struct EsRommCollectionSystemPath
	{
		EsText system;
		EsText path;
	};

	void es_romm_apply_es_collections(bool active, EsText snapshotPath, EsText collectionsFolder, EsText ownedManifestPath, EsText configDirectory, EsTexts collections, EsTexts hiddenSystems, const EsRommCollectionSystemPath* paths, size_t pathCount, const EsRommCollectionsHost* host);

	bool es_romm_collections_write(EsText file, const EsRommSnapshotCollection* collections, size_t count);
	bool es_romm_collections_read(EsText file, void* out, void (*add)(void* out, const EsRommSnapshotCollection* collection));
	// The media that the server stores for a page of games (GET /api/roms/media)
	void es_romm_stored_media_read(const EsJson* json, size_t node, void* out, void (*add)(void* out, int32_t rom, EsText path, int64_t size));

	// The library snapshot kept in the cache of a server (one XML file per system). The texts are only valid during
	// the call that gives them, and the functions that receive them must not throw.
	struct EsRommCatalogPart
	{
		int32_t id;
		EsText path;
		int64_t size;
		int32_t romId;
	};

	struct EsRommCatalogMedia
	{
		EsText url;
		EsText file;
		int64_t size;
	};

	struct EsRommCatalogRecord
	{
		int32_t romId;
		int32_t platformId;
		int32_t fileId;
		int64_t size;
		EsText system;
		EsText fileName;
		EsText updatedAt;
		int32_t inPlaylist;
		EsText kind;
		EsText folderName;
		const EsRommCatalogPart* parts;
		size_t partsCount;
		EsTexts discs;
		const EsRommCatalogMedia* medias;   // one for each Romm::Media
		size_t mediasCount;
		int32_t cheevosId;
		EsText cheevosHash;
		EsText name;
		EsText description;
		EsText releaseDate;
		EsText developer;
		EsText publisher;
		EsText genre;
		EsText players;
		EsText rating;
	};

	bool es_romm_catalog_write(EsText file, EsText system, const EsRommCatalogRecord* records, size_t count);
	bool es_romm_catalog_read(EsText file, void* out, void (*add)(void* out, const EsRommCatalogRecord* record));

	// The state of the library in memory: systems of es_systems, snapshots, games downloaded or not
	struct EsRommRemoteGame
	{
		int32_t romId;
		int32_t fileId;
		int64_t size;
		EsText fileName;
		EsText kind;
		EsText folderName;
		const EsRommCatalogPart* parts;
		size_t partsCount;
		EsTexts discs;
		const EsRommCatalogMedia* medias;   // one for each Romm::Media
		size_t mediasCount;
	};

	void es_romm_catalog_begin();
	void es_romm_catalog_add_system(EsText name, EsText fullName, EsText path, EsText extensions);
	bool es_romm_catalog_prepare_library(bool usable, EsText baseUrl, EsText libraryDir, EsText collectionsSnapshot, EsTexts mediaDirs, EsTexts hiddenSystems, int32_t image, bool syncFavorites);
	bool es_romm_catalog_active();
	size_t es_romm_catalog_system_count();
	size_t es_romm_catalog_cached_count(size_t media);
	bool es_romm_catalog_has_games(EsText system);
	void es_romm_catalog_defined_systems(void* out, void (*add)(void* out, EsText system));
	void es_romm_catalog_system_full_name(EsText system, void* out, EsAppend append);
	void es_romm_catalog_system_path(EsText system, void* out, EsAppend append);
	void es_romm_catalog_system_extensions(EsText system, void* out, void (*add)(void* out, EsText extension));
	void es_romm_catalog_base_url(void* out, EsAppend append);
	bool es_romm_catalog_get_remote(EsText path, void* out, void (*set)(void* out, const EsRommRemoteGame* game));
	bool es_romm_catalog_get_known(EsText path, void* out, void (*set)(void* out, const EsRommRemoteGame* game));
	void es_romm_catalog_register_remote(EsText path, const EsRommRemoteGame* game);
	void es_romm_catalog_set_known(EsText path, const EsRommRemoteGame* game, int32_t romId);
	int32_t es_romm_catalog_rom_id(EsText path);
	int32_t es_romm_catalog_image_media();
	void es_romm_catalog_media_dir(size_t media, void* out, EsAppend append);
	bool es_romm_catalog_is_cached(size_t media, EsText file);
	bool es_romm_catalog_is_favorite(EsText system, EsText file);
	// The injection of the snapshot of a system into its games
	struct EsRommInjectHost
	{
		void* context;
		uint8_t (*existingKind)(void* context, EsText path);   // 0 none, 1 not a game, 2 a game
		void* (*gameOf)(void* context, EsText path);
		void* (*createGame)(void* context, EsText path);   // null when the system cannot load it
		bool (*fileExists)(void* context, EsText path);
		void (*setRemote)(void* context, void* game);
		void (*setMetadata)(void* context, void* game, int32_t field, EsText value);   // field is a MetaDataId
		void (*getMetadata)(void* context, void* game, int32_t field, void* out, EsAppend append);
		bool (*wasChanged)(void* context, void* game);
		void (*resetChanged)(void* context, void* game);
		void (*convertGenre)(void* context, void* game);
	};
	struct EsRommInjectResult
	{
		bool parsed;
		size_t added;
	};
	void es_romm_catalog_inject(EsText system, EsText startPath, EsText snapshotFile, bool afterGamelist, EsText cacheRoot, const EsRommInjectHost* host, EsRommInjectResult* out);

	// The catalog of the emulators. The texts and the lists are only valid during the call that gives them, and the
	// functions that receive them must not throw.
	enum EsBuildKind : int32_t
	{
		ES_BUILD_APPIMAGE,
		ES_BUILD_ARCHIVE,
		ES_BUILD_FLATPAK,
	};

	struct EsBuild
	{
		EsBuildKind kind;
		EsText url;
		EsText version;
		EsText sha256;
		uint64_t size;
		EsText program;   // of an archive
		EsText portableMark;
		EsText reference;   // of a Flatpak
		EsText remote;
	};

	struct EsBuilds
	{
		const EsBuild* items;
		size_t count;
	};

	struct EsCatalogEmulator
	{
		EsText id;
		EsText name;
		EsText description;
		EsText homepage;
		EsText license;
		EsText logo;
		EsTexts systems;
		EsTexts binaries;
		EsBuilds builds;
	};

	struct EsCatalogCore
	{
		EsText id;
		EsText name;
		EsText description;
		EsTexts systems;
		EsText url;
		EsText version;
	};

	struct EsCatalogReader
	{
		void* out;
		void (*addEmulator)(void* out, const EsCatalogEmulator* emulator);
		void (*addCore)(void* out, const EsCatalogCore* core);
		void (*setCoreInfo)(void* out, EsText url);
		void (*setError)(void* out, EsText error);
	};

	bool es_catalog_read(EsText json, EsText architecture, EsText url, const EsCatalogReader* reader);
	// Paths and rules of the installer
	void es_catalog_url(EsText setting, void* out, EsAppend append);
	bool es_catalog_visual_cpp_succeeded(int32_t code);
	bool es_catalog_zip_entry_allowed(EsText name);
	void es_catalog_flathub_repo(void* out, EsAppend append);
	void es_catalog_file_name_of_url(EsText url, void* out, EsAppend append);
	void es_catalog_installed_path(EsText emulators, void* out, EsAppend append);
	void es_catalog_installed_emulator_path(EsText emulators, EsText id, void* out, EsAppend append);
	bool es_catalog_moved_command(EsText command, EsText oldPath, EsText newPath, void* out, EsAppend append);
	void es_catalog_downloads_path(EsText cache, void* out, EsAppend append);
	void es_catalog_flatpak_user_path(EsText dataHome, EsText home, void* out, EsAppend append);
	void es_catalog_flatpak_app_path(EsText root, EsText reference, void* out, EsAppend append);
	void es_catalog_core_download_path(EsText downloads, EsText file, void* out, EsAppend append);
	void es_catalog_core_staging_path(EsText downloads, EsText id, void* out, EsAppend append);
	void es_catalog_core_target_path(EsText cores, EsText file, void* out, EsAppend append);
	void es_catalog_core_info_path(EsText cores, EsText id, void* out, EsAppend append);
	void es_catalog_core_info_archive(EsText downloads, void* out, EsAppend append);
	bool es_catalog_core_archive_entry(EsText name, EsText file);
	bool es_catalog_core_info_entry(EsText name);
	bool es_catalog_core_extra_dir(EsText path, void* out, EsAppend append);
	bool es_catalog_core_found(EsText file, EsTexts dirs, void* context, bool (*exists)(void* context, EsText path));
	bool es_catalog_found_system(const uint8_t* binariesFound, size_t binariesCount, const uint8_t* flatpaksFound, size_t flatpaksCount);
	void es_catalog_emulator_download_path(EsText downloads, EsText id, EsText url, void* out, EsAppend append);
	void es_catalog_emulator_staging_path(EsText emulators, EsText id, void* out, EsAppend append);
	void es_catalog_emulator_target_path(EsText emulators, EsText id, void* out, EsAppend append);
	void es_catalog_program_pattern(bool isArchive, EsText archiveProgram, void* out, EsAppend append);
	void es_catalog_emulator_program_path(EsText target, EsText relative, void* out, EsAppend append);
	void es_catalog_system_roots(EsText configDir, EsText esPath, EsTexts configPaths, EsTexts dataPaths, void* out, EsAppend add);
	bool es_catalog_is_safe_id(EsText id);

	// What ES installed
	struct EsInstalledItem
	{
		bool isCore;
		EsText id;
		EsText kind;
		EsText version;
		EsText path;
		EsText reference;
		EsTexts command;
	};

	struct EsInstalledItems
	{
		const EsInstalledItem* items;
		size_t count;
	};

	void es_installed_read(EsText json, void* out, void (*add)(void* out, const EsInstalledItem* item));
	void es_installed_write(EsInstalledItems items, void* out, EsAppend append);

	// What ES can do with an item of the catalog
	enum class EsCatalogState : uint8_t
	{
		Available,
		Installed,
		UpdateAvailable,
		System,
	};
	int32_t es_catalog_preferred_build(EsBuilds builds, bool flatpakAvailable);   // -1 when there is none
	EsText es_catalog_type_name(int32_t kind);   // of an EsBuildKind, static
	void es_catalog_architecture(EsText machine, void* out, EsAppend append);   // as uname -m reports it
	EsCatalogState es_catalog_emulator_state(EsBuilds builds, bool hasInstalled, EsText installedType, EsText installedVersion, bool flatpakAvailable, bool foundInPath);
	EsCatalogState es_catalog_core_state(bool hasInstalled, EsText installedVersion, EsText coreVersion, bool foundInSystem);

	// The folder of an emulator. "mark": what makes it keep its settings there, empty if nothing does.
	bool es_emulator_folder_prepare(EsText folder, EsText mark);   // what was just extracted
	// The settings of the emulator are kept. "isKnown": it is in the list of what ES installed
	bool es_emulator_folder_replace(EsText folder, EsText prepared, bool isKnown);
	bool es_emulator_folder_has_own_files(EsText folder);   // settings or saves
	bool es_emulator_folder_uninstall(EsText folder, bool keepsOwn);
	bool es_emulator_lacks_visual_cpp(EsText program);

	// The shortcut in the games folder that opens an installed emulator with the settings of ES
	struct EsEmulatorShortcutPlaces
	{
		EsText games;    // Paths::getRomsPath()
		EsText configs;  // Paths::getConfigPath() + "/emulators"
		EsText saves;
		EsText cache;
		EsText bios;
	};

	// If they fail, "append" receives why
	bool es_emulator_shortcut_install(EsText id, EsText name, EsTexts command, const EsEmulatorShortcutPlaces* places, void* error, EsAppend append);
	bool es_emulator_shortcut_remove(EsText id, EsText games, void* error, EsAppend append);

	// The last release of ES
	struct EsRelease
	{
		EsText version;
		EsText tag;
		EsText date;
		EsText page;
	};

	struct EsPackage
	{
		EsText platform;
		EsText file;
		EsText sha256;
		uint64_t size;
	};

	struct EsReleaseReader
	{
		void* out;
		void (*setRelease)(void* out, const EsRelease* release);
		void (*addPackage)(void* out, const EsPackage* package);
		void (*setError)(void* out, EsText error);
	};

	int32_t es_version_compare(EsText a, EsText b);   // less than 0 when a is before b
	bool es_update_can_go_back(bool isStableChannel, EsText installed);   // a pre-release is installed
	enum class EsUpdateOffer : uint8_t
	{
		UpToDate,
		Newer,
		Back,   // the latest stable version, with a pre-release installed
	};
	EsUpdateOffer es_update_offer(EsText latest, EsText installed, bool isStableChannel);

	// The challenges. The definitions stay valid until es_challenge_close; the other texts, only during the call
	struct EsChallenge;
	struct EsChallengeWatch;

	struct EsChallengeInfo
	{
		EsText id;
		EsText name;
		EsText description;
		EsText genre;   // fight, race, action, or nothing
		EsText system;
		EsText core;
		EsText end;
		bool timed;   // the score is a time in hundredths of a second, and the lowest one is the best
	};

	struct EsChallengeSession
	{
		size_t runs;
		size_t valid;
		int64_t best;
		bool readable;
		bool saved;
	};

	struct EsChallengeRun
	{
		EsText key;
		EsText refused;
		int64_t time;
		int64_t score;
		int64_t seconds;
		bool finished;
		bool sent;
	};

	struct EsScores
	{
		const int64_t* items;
		size_t count;
	};

	// These must not throw
	typedef void (*EsAddChallenge)(void* out, EsChallenge* challenge);
	typedef void (*EsAddChallengeOption)(void* out, EsText key, EsText value);
	typedef void (*EsAddChallengeRun)(void* out, const EsChallengeRun* run);
	typedef void (*EsAddChallengeScore)(void* out, EsText player, int64_t score, bool finished);

	void es_challenges_read(EsText json, void* out, EsAddChallenge add, void* errors, EsAppend append);
	void es_challenge_close(EsChallenge* challenge);
	EsChallengeInfo es_challenge_info(const EsChallenge* challenge);
	void es_challenge_games(const EsChallenge* challenge, void* out, EsAppend append);
	void es_challenge_hashes(const EsChallenge* challenge, void* out, EsAppend append);
	void es_challenge_options(const EsChallenge* challenge, void* out, EsAddChallengeOption add);
	// 0: can be played, 1: not started, 2: over. "days" is what is left, or -1
	uint8_t es_challenge_period(const EsChallenge* challenge, int64_t* days);
	uint16_t es_challenge_port();   // 0 when there is none
	EsChallengeWatch* es_challenge_watch(const EsChallenge* challenge, uint16_t port, EsScores scores, EsText started, EsText continued, EsText settings, EsText rank);
	EsChallengeSession es_challenge_finish(EsChallengeWatch* watch, const EsChallenge* challenge, EsText history);
	void es_challenge_abandon(EsChallengeWatch* watch);   // when the game did not start: nothing is written
	void es_challenge_runs(EsText history, EsText id, bool timed, void* out, EsAddChallengeRun add);
	bool es_challenge_sent(EsText history, EsText key);
	bool es_challenge_scores(EsText json, bool timed, void* out, EsAddChallengeScore add);

	// Who the player is online: a secret key, the friend code made from it, and a name. They give nothing when it is wrong.
	void es_online_new_key(void* out, EsAppend append);
	void es_online_code(EsText key, void* out, EsAppend append);
	void es_online_read_key(EsText typed, void* out, EsAppend append);   // as es_online_new_key writes it
	void es_online_forget(EsText key, void* out, EsAppend append);       // what to send so that the server removes the player
	void es_online_replace(EsText old, EsText next, void* out, EsAppend append);   // the same, to put the player on another key
	void es_online_name(EsText typed, void* out, EsAppend append);

	// The matches between two players. The definitions stay valid until es_versus_close; the other texts, only during the call
	struct EsVersus;
	struct EsVersusWatch;
	struct EsVersusBridge;

	struct EsVersusInfo
	{
		EsText id;
		EsText name;
		EsText genre;   // fight, race, action, or nothing
		EsText system;
		EsText core;
		EsText bios;   // the archive of the machine, without extension, or nothing
		EsText cartridge;   // the file of the game of a console, that ES knows by its content, or nothing
		bool isCoop;   // both players are on the same side: nobody wins
		bool isFlycast;   // Flycast runs it, and not a core of RetroArch
	};

	enum class EsVersusFiles : uint8_t
	{
		Right,
		Damaged,
		Different,
		NoBios
	};

	struct EsVersusRoom
	{
		EsText host;
		EsText game;
		EsText address;
		uint16_t port;
		EsVersusPrints prints;
	};

	struct EsVersusScore
	{
		size_t won;
		size_t lost;
		size_t drawn;
		size_t abandoned;
	};

	typedef void (*EsAddVersusRoom)(void* out, const EsVersusRoom* room);   // must not throw

	EsVersus* es_versus_read(EsText json, void* error, EsAppend append);   // null when it is wrong
	void es_versus_close(EsVersus* versus);
	EsVersusInfo es_versus_info(const EsVersus* versus);
	void es_versus_games(const EsVersus* versus, void* out, EsAppend append);
	// What is wrong with the files of the player, and the names of what is absent when they are different
	EsVersusFiles es_versus_check(const EsVersus* versus, EsText game, EsText bios, void* out, EsAppend append);
	bool es_versus_has_print(const EsVersus* versus, uint16_t print);   // does the host have this game of a console?
	void es_versus_new_code(void* out, EsAppend append);
	void es_versus_read_code(EsText typed, void* out, EsAppend append);   // the code, then its password, or nothing
	bool es_versus_prints(EsText game, EsText core, EsVersusPrints* prints);
	void es_versus_host_name(EsText player, EsText code, EsVersusPrints prints, void* out, EsAppend append);
	void es_versus_find_near(EsText code, void* out, EsAddVersusRoom add);   // takes about one second
	// "side" is 0 for the player on the left. Null when it cannot start
	EsVersusWatch* es_versus_watch(const EsVersus* versus, uint16_t port, size_t side, EsText started, EsText won, EsText lost, EsText draw);
	EsVersusScore es_versus_finish(EsVersusWatch* watch);
	// Gives the password to the host in place of RetroArch, which must join "port" on this computer. Null when it cannot
	EsVersusBridge* es_versus_open_bridge(EsText address, uint16_t hostPort, EsText password, uint16_t* port);
	void es_versus_close_bridge(EsVersusBridge* bridge);

	// The search of an opponent, with the server of ES. "ping" is in milliseconds, zero when the relay does not answer
	struct EsVersusRelay
	{
		EsText name;
		EsText place;   // "address|port"
		uint16_t ping;
	};

	struct EsVersusOpponent
	{
		EsText name;
		EsText code;
		EsText relay;   // its name
		EsText avatar;   // empty without a profile
		uint16_t ping;
		uint8_t color;
		bool isHost;
	};

	struct EsVersusPlayer
	{
		EsText name;
		EsText key;   // secret: only a sum of it is sent. Empty without a profile
		EsText avatar;
		uint8_t color;
	};

	enum class EsVersusSearchState : uint8_t
	{
		Waiting,
		Matched,
		Ready,     // both players accepted the match
		Refused,   // the opponent did not
		Unknown,   // the server forgot this player: search again
		Wrong
	};

	typedef void (*EsSetVersusOpponent)(void* out, const EsVersusOpponent* opponent);   // must not throw

	void es_versus_measure(EsVersusRelay* relays, size_t count);   // takes one to two seconds
	void es_versus_search(const EsVersus* versus, const EsVersusPlayer* player, EsText game, EsText core, const EsVersusRelay* relays, size_t count,
	    void* out, EsAppend append);
	void es_versus_ticket(EsText answer, void* out, EsAppend append);
	int32_t es_versus_waiting(EsText answer, const EsVersus* versus);   // how many players, or -1 when the answer is wrong
	// The ranking of the challenges of ES, on the same server. The run is only given for a player who has a key
	struct EsChallengeBest
	{
		int64_t score;   // 0 when there is none
		int64_t seconds;
		bool finished;
	};

	struct EsChallengeOwn
	{
		uint32_t place;   // from 1, or 0 when the server has no score of the player
		int64_t score;
	};

	void es_challenge_ask_ranking(EsText id, const EsVersusPlayer* player, const EsChallengeBest* best, void* out, EsAppend append);
	bool es_challenge_ranking(EsText answer, EsChallengeOwn* own, void* out, EsAddChallengeScore add);

	EsVersusSearchState es_versus_search_state(EsText answer, void* out, EsSetVersusOpponent set);

	// The ranking of the matches
	enum class EsVersusStage : uint8_t
	{
		Idle,   // between two matches
		Started,
		Rounds   // at least one was won
	};

	enum class EsVersusStandingState : uint8_t
	{
		Open,
		Over,      // nothing will change anymore
		Unknown,   // not a match for the ranking
		Wrong
	};

	struct EsVersusStanding
	{
		EsVersusStandingState state;
		uint32_t counted;
		int32_t rating;
		int32_t change;
	};

	struct EsVersusRecord
	{
		int32_t rating;
		uint32_t won;
		uint32_t lost;
		uint32_t drawn;
	};

	struct EsVersusRanked
	{
		EsText name;
		EsText avatar;
		uint8_t color;
		EsVersusRecord record;
	};

	struct EsVersusOwnRank
	{
		bool known;       // false for somebody who did not play this game
		uint32_t place;   // from 1, or 0 before enough matches
		uint32_t missing;
		EsVersusRecord record;
	};

	typedef void (*EsAddVersusRanked)(void* out, const EsVersusRanked* player);   // must not throw

	// The results since the start, one letter for each match
	EsVersusStage es_versus_progress(const EsVersusWatch* watch, void* out, EsAppend append);
	void es_versus_news(EsText ticket, EsText results, EsVersusStage stage, bool left, void* out, EsAppend append);
	EsVersusStanding es_versus_standing(EsText answer);
	void es_versus_ask_ranking(const EsVersus* versus, EsText key, void* out, EsAppend append);   // the key can be empty
	bool es_versus_ranking(EsText answer, EsVersusOwnRank* own, void* out, EsAddVersusRanked add);

	// The lights of the handheld consoles
	enum EsLight : uint8_t
	{
		ES_LIGHT_OTHER,
		ES_LIGHT_RG_VITA_PRO,
		ES_LIGHT_CUBEXX,
		ES_LIGHT_LEGION_GO_S,
		ES_LIGHT_LEGION_GO,
		ES_LIGHT_COLOR,   // it has a file with its colors
		ES_LIGHT_MONOCHROME,
		ES_LIGHT_ADDRESSABLE   // one file for each color
	};

	EsLight es_led_light(EsText path);
	bool es_led_read(EsText text, int32_t (*color)[3]);   // red, green and blue. False if it is not a color
	void es_led_write(const int32_t (*color)[3], EsText channels, void* out, EsAppend append);

	// The names of the genres in the language of ES (GameGenre)
	uint32_t es_genre_locale(EsText language);   // 0: English, 1: French, 2: Portuguese, 3: German, 4: Spanish, 5: Japanese
	size_t es_genre_pick(uint32_t locale, EsTexts names);   // English, French, German, Spanish, Portuguese and Japanese

	// The settings that each system can have in its own way (SystemDataSettings)
	bool es_system_bool_setting(bool global, EsText scoped);
	bool es_system_show_filenames(bool global, EsText scoped);
	void es_system_folder_view_mode(EsText global, EsText scoped, bool isBundle, bool isWindowsInstallers, void* out, EsAppend append);
	bool es_system_show_favorites_icon(EsText name);
	bool es_system_cheevos_icon_applies(EsText name, bool globalCheevos);
	bool es_system_show_cheevos_icon(bool isCollection, bool isSupported);
	int32_t es_system_choice_setting(EsText global, EsText scoped);

	// Flags of a game from its metadata (FileDataFlags)
	bool es_game_is_favorite(EsText value);
	bool es_game_is_hidden(EsText value);
	bool es_game_is_kid_game(EsText value);
	bool es_game_has_cheevos(EsText id);

	// The texts of a system for its play time and its number of games (SystemDataProperty)
	void es_system_game_time_text(int64_t seconds, void* out, EsAppend append);
	bool es_system_total_text(int32_t total, int32_t visible, void* out, EsAppend append);   // false when they are equal, with nothing written

	// The kind of the exit code of a game (FileDataLaunchCodes)
	enum EsLaunchExit : uint8_t
	{
		ES_LAUNCH_EXIT_OTHER,
		ES_LAUNCH_EXIT_UNEXPECTED,
		ES_LAUNCH_EXIT_BAD_ARGUMENTS,
		ES_LAUNCH_EXIT_INVALID_CONFIGURATION,
		ES_LAUNCH_EXIT_UNKNOWN_EMULATOR,
		ES_LAUNCH_EXIT_MISSING_EMULATOR,
		ES_LAUNCH_EXIT_MISSING_CORE,
		ES_LAUNCH_EXIT_MESSAGE_FILE
	};
	uint8_t es_launch_exit(int32_t code);   // as EsLaunchExit

	// The random background playlist of a system (SystemRandomPlaylist)
	uint8_t es_random_playlist_type(EsText name);   // as SystemRandomPlaylist::PlaylistType
	void es_random_playlist_key(EsText system, uint8_t kind, void* out, EsAppend append);
	int32_t es_random_playlist_next(EsTexts paths, size_t start, void* context, bool (*exists)(void* context, EsText path));   // -1 if none exists

	// Where the files of a system are (SystemDataTheme)
	EsText es_system_config_path(EsText custom, bool customExists, EsText found, EsText fallback);
	void es_system_gamelist_path(EsText root, EsText name, EsText data, bool rootExists, bool localExists, void* out, EsAppend append);
	void es_system_theme_path(EsText rootTheme, bool rootExists, EsText localTheme, bool localExists, void* out, EsAppend append);

	// Paths and settings of the emulator of a game (FileDataEmulator)
	void es_game_key_mapping_path(EsText path, bool isDirectory, void* out, EsAppend append);
	void es_game_p2k_path(EsText path, bool isDirectory, void* out, EsAppend append);
	EsText es_game_current_setting(EsText game, EsText system, EsText global);
	// The notifications of the content installer
	// Gives the text before ">>>" and writes the percentage. False when there is no ">>>"
	bool es_content_installer_progress(EsText info, int32_t* percent, void* out, EsAppend append);
	struct EsContentQueue;
	EsContentQueue* es_content_queue_new();
	void es_content_queue_free(EsContentQueue* queue);
	bool es_content_queue_enqueue(EsContentQueue* queue, int32_t kind, EsText name);
	bool es_content_queue_is_queued(const EsContentQueue* queue, int32_t kind, EsText name);
	bool es_content_queue_next(EsContentQueue* queue, int32_t* kind, void* out, EsAppend append);
	void es_content_queue_finish(EsContentQueue* queue, int32_t kind, EsText name);
	void es_content_installer_counter(int32_t current, int32_t size, void* out, EsAppend append);   // " 1/3"

	// The background hasher: the bits of ThreadedHasher::HasherType
	int32_t es_hasher_progress(size_t remaining, size_t total);   // before the game at the front is taken
	uint32_t es_hasher_game_work(uint32_t kind, bool force, bool isRemote, EsText crc32, EsText cheevosHash, EsText path);   // 1 CRC32, 2 cheevos hash
	bool es_hasher_system_selected(uint32_t kind, bool netplaySupported, bool cheevosSupported, bool passesFilter, bool isGroup, bool isCollection,
	    bool isGameSystem, bool hasRoot, bool isGroupChild, bool isHidden, bool isVisible);
	void es_hasher_format_name(EsText system, EsText name, void* out, EsAppend append);
	void es_hasher_uppercase_hash(EsText hash, void* out, EsAppend append);
	uint32_t es_hasher_thread_count(uint32_t hardware);
	uint32_t es_hasher_startup_kind(bool cheevosCheck, bool netplayEnabled, bool netplayCheck);
	bool es_system_can_load_threaded(uint32_t hardwareThreads, bool threadedLoading);

	// Zaparoo: the health answer and the JSON-RPC request that writes a card
	bool es_zaparoo_health_answer(EsText answer);
	void es_zaparoo_write_body(EsText uuid, EsText name, void* out, EsAppend append);
	EsText es_zaparoo_health_url();
	EsText es_zaparoo_write_url();
	EsText es_zaparoo_write_header();

	// Installing an update of ES
	bool es_self_update_can_install(EsText platform, bool hasPkexec);
	void es_self_update_platform_command(EsText helper, void* out, EsAppend append);
	void es_self_update_install_command(EsText helper, EsText channel, void* out, EsAppend append);
	void es_self_update_platform(EsText output, void* out, EsAppend append);   // its first non-empty line, trimmed
	bool es_self_update_unauthorized(int32_t code);
	bool es_self_update_should_notify(EsText releaseVersion, EsText current, EsText notified);

	// The RetroAchievements progress of the running game
	struct EsRaRunningAchievement
	{
		EsText id;
		EsText title;
		EsText description;
		EsText points;
		EsText badgeName;
		EsText dateEarned;
		EsText dateEarnedHardcore;
	};
	// Gives { "hardcore": ..., "won": ..., "total": ..., "achievements": [...] } with the unlocked ones first, or {}
	void es_ra_running_json(bool hasProgress, bool hardcore, int32_t wonSoftcore, int32_t wonHardcore, int32_t total, const EsRaRunningAchievement* achievements,
	    size_t count, void* out, EsAppend append);
	bool es_ra_cheevos_active(EsText username, EsText setting, EsText cheevosId, bool supported);
	bool es_ra_running_refresh_due(int32_t id, int32_t cachedId, double elapsedSeconds);
	bool es_ra_running_keep_cache(int32_t newId, int32_t requestedId, int32_t cachedId);
	bool es_ra_running_can_show(int32_t cachedId, int32_t requestedId, size_t achievementCount, int32_t total);
	int32_t es_ra_console_for_platforms(const uint32_t* platforms, size_t count);
	enum EsRaHashPlan : uint8_t
	{
		ES_RA_HASH_FILE,
		ES_RA_HASH_MD5,
		ES_RA_HASH_ARCHIVE
	};
	EsRaHashPlan es_ra_hash_plan(int32_t console, bool fromZipContents, EsText extension);
	bool es_ra_archive_content_file(EsTexts files, void* out, EsAppend append);
	void es_ra_archive_temp_folder(EsText temp, EsText file, void* out, EsAppend append);
	bool es_ra_user_agent(EsText login, EsText version, void* out, EsAppend append);
	void es_ra_api_url(EsText method, EsText login, EsText parameters, void* out, EsAppend append);
	EsText es_ra_username(EsText given, EsText setting);

	// The emulator and core of a launch, chosen for es-launcher
	struct EsGameSelection
	{
		EsText emulator;   // points into the arguments or is static
		EsText core;
	};
	EsGameSelection es_game_base_selection(EsText gameEmulator, EsText gameCore, bool hasChallenge, EsText challengeCore, bool hasVersus, bool versusFlycast, EsText versusCore);
	int32_t es_game_netplay_core(EsText selectedCore, EsText requestedCore, EsTexts cores);   // -1 when none
	enum class EsLauncherAction : uint8_t
	{
		Continue,
		Disable,
		Use,
	};
	EsLauncherAction es_game_eslauncher_action(EsText value, bool isLocked);
	struct EsSaveStateChoice
	{
		bool autoSave;
		bool hasSlot;
		int32_t slot;
		bool hasFile;
	};
	EsSaveStateChoice es_game_save_state(bool valid, int32_t slot);
	int32_t es_game_latest_save_slot(bool enabled, const int32_t* slots, size_t count);   // -1 when save states are disabled
	bool es_save_state_active(EsText configEmulator, EsText configCore, EsText defaultEmulator, EsText defaultCore);
	void es_game_path_or_default(EsText path, EsText fallback, void* out, EsAppend append);
	void es_game_subpath(EsText folder, EsText name, void* out, EsAppend append);
	void es_game_non_empty_paths(EsTexts paths, void* out, EsAppend add);
	struct EsGameNetplay
	{
		uint8_t mode;   // 1 host, 2 client, 3 spectator
		EsText host;
		int32_t port;   // 0: keep the default
		EsText password;
		EsText session;
	};
	bool es_game_netplay(int32_t mode, EsText ip, int32_t port, EsText password, EsText session, EsGameNetplay* out);
	bool es_game_use_x11_env(bool controlCenter, EsText videoDriver, bool hasDisplay);
	void es_game_launch_id(int32_t pid, int64_t tick, void* out, EsAppend append);

	// Pure parts of the system API: the screen backlight and the name of the application
	int32_t es_brightness_percent(int32_t value, int32_t max);   // of a backlight that goes from 0 to max
	bool es_brightness_value(int32_t percent, int32_t max, void* out, EsAppend append);   // false when max is 0
	void es_application_name(EsText aboutInfo, EsText version, void* out, EsAppend append);
	void es_api_ip_address(EsText result, void* out, EsAppend append);
	bool es_api_ip_connected(EsText address);

	// Pure rules of the system API: versions, free space, lists and themes
	void es_api_version_text(EsText text, void* out, EsAppend append);
	void es_api_free_space_info(uint64_t used, uint64_t total, void* out, EsAppend append);
	void es_api_hosts_name(EsText setting, void* out, EsAppend append);
	struct EsApiPair
	{
		EsText first;
		EsText second;
	};
	void es_api_shader_list(const EsApiPair* pairs, size_t count, void* out, EsAppend add);
	void es_api_media_list(EsTexts files, EsText extension, void* out, EsAppend add);
	void es_api_script_executables(int32_t script, void* out, EsAppend add);
	void es_api_themes_url(EsText setting, void* out, EsAppend append);
	void es_api_theme_folder_names(EsText themeName, EsText url, void* out, EsAppend add);
	void es_api_theme_install_folder(EsText user, EsText themes, EsText media, void* out, EsAppend append);
	void es_api_theme_extracted_folder(EsText base, EsText themeFileName, EsText branch, bool withBranch, void* out, EsAppend append);
	void es_api_theme_uninstall_folder(EsText installFolder, EsText themeFileName, bool withMaster, void* out, EsAppend append);
	bool es_api_wifi_needs_connect(EsText ssid, EsText connected);
	bool es_api_led_colors_allowed(EsText mode, int32_t red, int32_t green, int32_t blue);
	bool es_api_led_enabled(EsText setting);
	void es_api_led_setting_color(EsText text, int32_t (*color)[3]);

	// The checks of the network thread
	struct EsNetworkPad
	{
		int32_t id;
		EsText name;
		EsText device;
		EsText status;
		EsText path;
		int32_t battery;
	};
	int32_t es_network_pad_battery(EsText status, int32_t battery);   // -1 while charging
	bool es_network_pad_changed(const EsNetworkPad* oldPad, const EsNetworkPad* newPad);
	bool es_network_token_changed(EsText token, EsText saved);
	bool es_network_pads_changed(const EsNetworkPad* oldPads, size_t oldCount, const EsNetworkPad* newPads, size_t newCount);
	bool es_network_cheevos_check_enabled(bool enabled, EsText username, EsText password);
	// The filters of a folder listing
	struct EsFolderFilter;
	EsFolderFilter* es_folder_filter_recursive(bool globalShowHidden, EsText scopedShowHidden, bool isKiosk, bool isKid, bool wantsOnlyGames,
	    bool isGameSystem, bool isCollection, EsText hiddenExtensions);
	EsFolderFilter* es_folder_filter_view(bool globalShowHidden, EsText scopedShowHidden, bool forceDisableFilters, bool isKiosk, bool isKid,
	    bool isGameSystem, bool isCollection, EsText hiddenExtensions);
	void es_folder_filter_close(EsFolderFilter* filter);   // accepts null
	bool es_folder_show_hidden(bool global, EsText scoped, bool isKiosk);
	bool es_folder_filter_hides_recursive(const EsFolderFilter* filter, bool hidden, bool kidGame, EsText fileName);
	bool es_folder_filter_hides_view(const EsFolderFilter* filter, bool hidden, bool kidGame, bool isGame, EsText fileName);
	int32_t es_folder_unique_game(const bool* hidden, size_t count, bool showHidden);   // -1 when there is not exactly one

	// The features that es_features*.cfg gives to emulators, cores and systems
	struct EsFeatureContribution
	{
		EsText emulator;
		EsText core;     // empty for the emulator itself
		EsText system;   // empty for the emulator or core itself
		uint32_t flags;
		const void* custom;   // a CustomFeatures* that C++ copies when it is applied
	};
	struct EsRuntimeFeatureCore
	{
		size_t emulator;
		EsText name;
	};
	struct EsSystemFeaturesHost
	{
		void* context;
		void (*setEmulator)(void* context, size_t emulator, uint32_t flags, const void* const* customs, size_t count);
		void (*setCore)(void* context, size_t emulator, size_t core, uint32_t flags, bool netplay, const void* const* customs, size_t count);
	};
	void es_system_features_apply(EsText systemName, EsTexts emulatorNames, const EsRuntimeFeatureCore* cores, size_t coreCount,
	    const EsFeatureContribution* contributions, size_t contributionCount, const EsSystemFeaturesHost* host);

	// The variables of the theme of a system
	struct EsSystemThemeVariables
	{
		bool showHelp;
		bool drawClock;
		EsText architecture;
		bool cheevos;
		EsText cheevosUsername;
		bool netplay;
		EsText netplayUsername;
		int32_t screenWidth;
		int32_t screenHeight;
		EsText screenRatio;
		bool screenVertical;
		bool cheevosSupported;
		bool isCollection;
		bool netplaySupported;
		bool autosaveSupported;
		bool sortByHardware;
		EsText hardwareType;
		EsText manufacturer;
		bool isGameSystem;
		bool collectionShowSystemInfo;
		EsText folderViewMode;
		int32_t releaseYear;
		EsText unknownYear;
	};
	void es_system_theme_variables(const EsSystemThemeVariables* values, void* out, void (*add)(void* out, EsText name, EsText value));

	// The view mode and grid size of a system
	EsText es_system_view_mode(EsText mode);
	void es_system_grid_size_setting(EsText text, void* out, EsAppend append);
	// The virtual keyboard that sends state shortcuts
	struct EsUinputStep
	{
		int32_t code;
		int32_t value;
		uint32_t delayUs;
	};
	size_t es_uinput_key_bits(int32_t* out, size_t capacity);
	size_t es_uinput_press_steps(int32_t code, int32_t modifier, EsUinputStep* out, size_t capacity);

	// The buttons and the file browser of the page of the metadata (es-utils/src/metadata_editor.rs)
	enum EsMetadataButton : uint8_t
	{
		ES_METADATA_SAVE = 1,
		ES_METADATA_SCRAPE = 2,
		ES_METADATA_DELETE = 4,
		ES_METADATA_CANCEL = 8,
	};
	uint8_t es_metadata_buttons(bool ignorePlatform, bool canDelete);   // a mask of EsMetadataButton
	void es_metadata_subtitle(EsText gamePath, EsText root, EsText home, void* out, EsAppend append);
	enum EsMetadataFileBrowser : uint8_t
	{
		ES_METADATA_VIDEO,
		ES_METADATA_DOCUMENT,
		ES_METADATA_IMAGES,
		ES_METADATA_FILES,
	};
	EsMetadataFileBrowser es_metadata_file_browser(EsMetadataEditor editor, bool hasParentExtensions);

}

#endif   // ES_RUST_H
