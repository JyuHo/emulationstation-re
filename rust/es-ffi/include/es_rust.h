#pragma once
#ifndef ES_RUST_H
#define ES_RUST_H

// The Rust code of ES, as C++ sees it. Written by hand: keep it in step with rust/es-ffi/src.
// Only the C++ classes that wrap these functions include it.

#include <cstddef>
#include <cstdint>

extern "C"
{
	// The fields belong to Rust; C++ only copies them.
	struct EsMd5
	{
		uint64_t length;
		uint32_t state[4];
		uint8_t buffer[64];
	};

	EsMd5 es_md5_new();
	void es_md5_update(EsMd5* md5, const uint8_t* data, size_t length);
	void es_md5_digest(const EsMd5* md5, uint8_t digest[16]);

	struct EsSha256
	{
		uint64_t length;
		uint32_t state[8];
		uint8_t buffer[64];
	};

	EsSha256 es_sha256_new();
	void es_sha256_update(EsSha256* sha, const uint8_t* data, size_t length);
	void es_sha256_digest(const EsSha256* sha, uint8_t digest[32]);
	bool es_sha256_file(const uint8_t* path, size_t length, uint8_t digest[32]);

	// Receives a text, or a piece of one, that is only valid during the call. It must not throw.
	typedef void (*EsAppend)(void* out, const uint8_t* data, size_t length);

	struct EsText
	{
		const uint8_t* data;
		size_t length;
	};

	struct EsTexts
	{
		const EsText* items;
		size_t count;
	};

	// Change the text in place and return its new length, never longer
	size_t es_text_lower(uint8_t* text, size_t length);
	size_t es_text_upper(uint8_t* text, size_t length);
	uint32_t es_code_lower(uint32_t code);
	uint32_t es_code_upper(uint32_t code);

	bool es_text_starts_with(EsText text, EsText start);
	bool es_text_ends_with(EsText text, EsText end);
	EsText es_text_trim(EsText text);   // a part of the given text

	// Give the result in pieces, to put end to end
	void es_text_replace(EsText text, EsText what, EsText with, void* out, EsAppend append);
	void es_text_shell_quote(EsText text, void* out, EsAppend append);
	void es_text_shell_escape(EsText text, void* out, EsAppend append);
	void es_text_remove_parenthesis(EsText text, void* out, EsAppend append);
	void es_text_remove_html_tags(EsText text, void* out, EsAppend append);

	// Give the texts they find one by one
	void es_text_split(EsText text, uint8_t separator, bool skipEmpty, void* out, EsAppend append);
	void es_text_split_any(EsText text, EsText separators, bool skipEmpty, void* out, EsAppend append);
	void es_text_extract(EsText text, EsText open, EsText close, bool keep, void* out, EsAppend append);

	// Without regard to case. The comparison is negative, zero or positive, like strcmp
	int32_t es_text_compare_ignore_case(EsText a, EsText b);
	bool es_text_starts_with_ignore_case(EsText text, EsText start);
	bool es_text_contains_ignore_case(EsText text, EsText what);
	bool es_text_contains_pinyin(EsText text, EsText what);

	// 0 when the text is not a number
	int32_t es_text_to_integer(EsText text);
	float es_text_to_float(EsText text);
	double es_text_to_double(EsText text);
	uint32_t es_text_from_hex(EsText text);

	// The character at a cursor, which moves to the next one: at most to the end of the text
	uint32_t es_text_code(EsText text, size_t* cursor);
	void es_code_text(uint32_t code, void* out, EsAppend append);
	// Moves by a number of characters, to the left if it is negative
	size_t es_text_move_cursor(EsText text, size_t cursor, int32_t amount);

	// The place of a text on the screen. The font stays in C++
	struct EsFont
	{
		void* font;
		bool (*advance)(void* font, uint32_t letter, float* advance);   // false if no font has the letter
		bool (*is_picture)(void* font, uint32_t letter);                // the theme draws a picture for it, as high as a line
		float letters;                                                  // space between the letters
		float line;                                                     // height of a line
	};

	struct EsTextSize
	{
		float width;
		float height;
	};

	EsTextSize es_text_size(EsText text, const EsFont* font);
	void es_text_tab_stops(EsText text, float start, float gap, const EsFont* font, void* out, void (*add)(void* out, float stop));   // where each column starts, the same one in all the lines
	void es_text_wrap(EsText text, float max_width, const EsFont* font, void* out, EsAppend append);   // adds new lines so that it fits
	EsTextSize es_text_cursor_place(EsText text, size_t cursor, float max_width, const EsFont* font);   // once the text is cut
	bool es_code_is_arabic(uint32_t letter);
	bool es_text_is_joined(EsText text, void* font, bool (*is_picture)(void* font, uint32_t letter));   // Arabic, alone

	// The letters of a Korean character, as strings that are never freed. Null for those it does not have
	struct EsKoreanLetters
	{
		const char* initial;
		const char* vowel;
		const char* last;
	};
	EsKoreanLetters es_korean_letters(uint32_t code);
	bool es_text_is_korean(EsText text, bool first);   // looks at the first character, or at the last one
	// Gives what replaces the character before the cursor when a letter is typed. False if it is not a letter
	bool es_korean_type(uint32_t before, uint32_t typed, void* out, EsAppend append);

	// Fields counted like those of tm
	struct EsDate
	{
		int32_t year;
		int32_t month;
		int32_t day;
		int32_t hour;
		int32_t minute;
		int32_t second;
	};
	EsDate es_date_parse(EsText text, EsText format);
	void es_date_format(EsDate date, EsText format, void* out, EsAppend append);
	int32_t es_days_in_month(int32_t year, int32_t month);   // 1 is January
	int32_t es_days_in_year(int32_t year);

	struct EsDuration
	{
		uint32_t days;
		uint32_t hours;
		uint32_t minutes;
		uint32_t seconds;
	};
	EsDuration es_duration(uint32_t seconds);
	void es_duration_clock(int64_t seconds, void* out, EsAppend append);

	// Paths, without the disk. Those that give an EsText give a part of the path
	void es_path_generic(EsText path, void* out, EsAppend append);     // single '/' between folders, none at the end
	void es_path_normalize(EsText path, void* out, EsAppend append);   // the same without "." and ".." folders
	bool es_path_is_absolute(EsText path);
	EsText es_path_parent(EsText path);
	EsText es_path_file_name(EsText path);
	EsText es_path_stem(EsText path);
	EsText es_path_extension(EsText path, bool withPoint);
	void es_path_change_extension(EsText path, EsText extension, void* out, EsAppend append);
	void es_path_names(EsText path, void* out, EsAppend append);   // gives the names one by one
	void es_path_combine(EsText folder, EsText name, void* out, EsAppend append);
	bool es_path_remove_common(EsText path, EsText common, EsText* rest);   // false if it is not in the folder
	// "./" and "~/" paths. An empty home folder is not used
	void es_path_create_relative(EsText path, EsText folder, EsText home, void* out, EsAppend append);
	// True if the result still has to be made canonical
	bool es_path_resolve(EsText path, EsText folder, EsText home, void* out, EsAppend append);

	// Expressions of the themes. The kind has the bits of MathExpr::ValueType: 2 for a number, 4 for a text
	struct EsValue
	{
		uint32_t kind;
		double number;
		EsText text;
	};

	// What the expressions find in C++. These functions must not throw
	struct EsExpressionHost
	{
		void* context;
		// False if there is no such variable. Null if there are no variables at all
		bool (*variable)(void* context, EsText name, EsValue* value);
		// False if there is no such function. Texts are in quotes, in the arguments and in the result
		bool (*call)(void* context, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append);
	};
	// Gives the text of the value through append. If the expression is wrong, returns false and gives the reason
	bool es_expression_evaluate(EsText text, bool asColor, const EsExpressionHost* host, EsValue* value, void* out, EsAppend append);

	bool es_color_is_valid(EsText text);
	bool es_color_parse(EsText text, uint32_t* color);   // 0xRRGGBBAA. False if the length of the text is wrong
	uint32_t es_color_mix(uint32_t first, uint32_t second, float percent);   // 0: the first one, 1: the second one

	// An animation of a theme. The times are in milliseconds
	struct EsAnimationRules
	{
		int32_t duration;
		int32_t repeat;   // 0: without end
		bool auto_reverse;
		uint8_t easing;   // ThemeAnimation::EasingMode
	};

	struct EsAnimationProgress
	{
		int32_t time;
		int32_t repeats;
		bool is_reversed;
	};

	// Moves the animation, and gives how far the property is between its first value (0) and its last one (1). False once it is over
	bool es_animation_update(EsAnimationProgress* progress, const EsAnimationRules* rules, int32_t elapsed, float* value);
	// After the animations of a storyboard. 0: some are still running, 1: it is over, 2: it starts again. enabled: without those that are turned off
	int32_t es_storyboard_next(size_t finished, size_t enabled, int32_t repeat, int32_t* played);

	// Themes. What they need of ES: these functions must not throw, and several threads can call them
	struct EsThemeHost
	{
		bool isSmallScreen;
		bool isVerticalScreen;
		bool showsHelp;
		EsText architecture;
		EsText themes;   // the folder of the user
		void (*setting)(EsText name, void* out, EsAppend append);
		bool (*exists)(EsText path);
		bool (*hasFile)(EsText path);   // also the files that are in ES
		void (*resolve)(EsText path, EsText folder, void* out, EsAppend append);
		bool (*call)(void* unused, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append);   // as in EsExpressionHost
		void (*log)(uint8_t level, EsText text);                                                                     // 0: error, 1: warning, 2: debug
	};
	enum EsThemeValueKind : uint8_t
	{
		ES_THEME_NONE,
		ES_THEME_TEXT,
		ES_THEME_COLOR,
		ES_THEME_FLOAT,   // numbers[0]
		ES_THEME_BOOL,
		ES_THEME_PAIR,
		ES_THEME_RECT
	};
	struct EsThemeValue
	{
		EsThemeValueKind kind;
		bool isTrue;
		uint32_t color;
		float numbers[4];
		EsText text;
	};
	enum EsThemeAnimationKind : uint8_t
	{
		ES_ANIMATION_RECT,
		ES_ANIMATION_PAIR,
		ES_ANIMATION_PATH,
		ES_ANIMATION_TEXT,
		ES_ANIMATION_COLOR,
		ES_ANIMATION_FLOAT,
		ES_ANIMATION_BOOL,
		ES_ANIMATION_SOUND
	};
	struct EsThemeAnimation
	{
		EsThemeAnimationKind kind;
		uint8_t easing;   // ThemeAnimation::EasingMode
		bool autoReverse;
		bool enabled;
		int32_t begin;
		int32_t duration;
		int32_t repeat;   // 0: forever
		EsText property;
		EsText enabledExpression;
		EsThemeValue from;
		EsThemeValue to;
	};
	struct EsThemeStoryboard
	{
		EsText event;
		int32_t repeat;
		int32_t repeatAt;
		const EsThemeAnimation* animations;
		size_t count;
	};
	struct EsThemeView
	{
		EsText name;
		EsText displayName;
		EsText baseType;
		EsText extraTransition;
		EsText extraTransitionDirection;
		float extraTransitionSpeed;
		bool isCustom;
		EsTexts orderedKeys;
	};
	// Receives a view, then its elements. What comes after `open` is for this element, until its `close`
	struct EsThemeVisitor
	{
		void* context;
		void (*view)(void* context, const EsThemeView* view);
		void (*open)(void* context, EsText name, EsText type, int32_t extra);
		void (*property)(void* context, EsText name, const EsThemeValue* value);
		void (*storyboard)(void* context, const EsThemeStoryboard* storyboard);
		void (*close)(void* context);
	};
	struct EsThemeVariable
	{
		EsText name;
		EsText text;
	};
	struct EsThemeVariables
	{
		const EsThemeVariable* items;
		size_t count;
	};
	struct EsThemeChoice
	{
		EsText subset;
		EsText name;
		EsText displayName;
		EsText subsetDisplayName;
		EsTexts appliesTo;
	};
	struct EsThemeInfo   // valid until the theme changes
	{
		EsText system;
		EsText defaultView;
		EsText defaultTransition;
	};
	struct EsTheme;
	EsTheme* es_theme_new(const EsThemeHost* host, EsText locale);   // null: without the settings of the user
	void es_theme_close(EsTheme* theme);
	EsTheme* es_theme_copy(const EsTheme* theme, EsText view);   // an empty name is for all the views
	// `path` is a file, or the XML itself. If it returns false, `append` receives why
	bool es_theme_load(EsTheme* theme, const EsThemeHost* host, EsText system, EsThemeVariables variables, EsText path, bool isFile, void* error, EsAppend append);
	bool es_theme_append(EsTheme* theme, const EsThemeHost* host, EsText path, bool perGameOverride);
	void es_theme_views(const EsTheme* theme, void* out, void (*add)(void* out, EsText name, EsText displayName));
	bool es_theme_visit(const EsTheme* theme, EsText view, const EsThemeVisitor* visitor);   // false if there is no such view
	void es_theme_choices(const EsTheme* theme, void* out, void (*add)(void* out, const EsThemeChoice* choice));
	EsThemeInfo es_theme_info(const EsTheme* theme);
	EsText es_theme_variable(const EsTheme* theme, EsText name);   // valid until the theme changes
	void es_theme_forget_files();                                  // they are read again by the next themes

	// What the components of the themes show: {game:name}. The objects are IBindable. These functions must not throw
	enum EsBindingKind : uint8_t
	{
		ES_BINDING_NONE,
		ES_BINDING_TEXT,   // the text goes to `append`, and so does a path
		ES_BINDING_PATH,
		ES_BINDING_INTEGER,
		ES_BINDING_NUMBER,
		ES_BINDING_BOOL,
		ES_BINDING_OBJECT
	};
	struct EsBindingProperty
	{
		EsBindingKind kind;
		bool isTrue;
		int32_t integer;
		double number;
		void* object;
	};
	struct EsBindingObjects
	{
		void (*kind)(void* object, void* out, EsAppend append);
		void* (*parent)(void* object);
		void (*property)(void* object, EsText name, EsBindingProperty* property, void* out, EsAppend append);
		void (*word)(uint8_t word, void* out, EsAppend append);   // 0: yes, 1: no, 2: unknown, 3: none
		bool (*call)(void* unused, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append);
	};
	struct EsBinder
	{
		const EsBindingObjects* objects;
		void* shown;   // or null
		void* global;
		void* settings;
		bool fillsBlanks;
	};
	enum EsBoundKind : uint8_t
	{
		ES_BOUND_TEXT,
		ES_BOUND_INTEGER,
		ES_BOUND_NUMBER,
		ES_BOUND_BOOL
	};
	struct EsBound
	{
		int32_t integer;
		double number;
		bool isTrue;
	};
	EsBound es_binding_value(const EsBinder* binder, EsText property, EsBoundKind kind, EsText text, void* out, void* error, EsAppend append);
	bool es_binding_is_enabled(const EsBinder* binder, EsText text);
	bool es_binding_text(const EsBinder* binder, EsText text, void* out, EsAppend append);   // false: gives why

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

	// The configuration of the system: lines key=value
	struct EsConfigValue
	{
		EsText key;
		EsText value;
	};
	bool es_config_read(EsText file, void* out, void (*add)(void* out, EsText key, EsText value));
	bool es_config_save(EsText file, const EsConfigValue* changes, size_t count);   // the file must exist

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

	// The settings of ES. The file can only be read by its owner
	enum EsSettingKind : uint8_t
	{
		ES_SETTING_BOOL,
		ES_SETTING_INT,
		ES_SETTING_FLOAT,
		ES_SETTING_TEXT
	};
	struct EsSetting
	{
		EsText name;
		EsText text;
		double number;   // the value, but for a text
		EsSettingKind kind;
	};
	bool es_settings_read(EsText file, void* out, void (*add)(void* out, const EsSetting* setting), void* error, EsAppend append);
	bool es_settings_save(EsText file, const EsSetting* list, size_t count);

	// An XML document. A node is a number: 0 is the document itself, or no node as a result. The texts that
	// it gives are valid until it is changed, and only the elements are given as nodes
	struct EsXml;
	EsXml* es_xml_new();
	void es_xml_close(EsXml* document);
	bool es_xml_read(EsXml* document, EsText file, bool keepsComments, void* error, EsAppend append);   // has what comes before an error
	bool es_xml_parse(EsXml* document, EsText text, bool keepsComments, void* error, EsAppend append);
	bool es_xml_save(const EsXml* document, EsText file, bool isTemporary, EsText indentation);
	uint32_t es_xml_first_child(const EsXml* document, uint32_t parent);
	uint32_t es_xml_next(const EsXml* document, uint32_t node);
	uint32_t es_xml_parent(const EsXml* document, uint32_t node);
	bool es_xml_starts_with_element(const EsXml* document, uint32_t node);   // and not with a text
	uint32_t es_xml_child(const EsXml* document, uint32_t parent, EsText name);
	EsText es_xml_name(const EsXml* document, uint32_t node);
	EsText es_xml_text(const EsXml* document, uint32_t node);
	void es_xml_set_text(EsXml* document, uint32_t node, EsText text);
	bool es_xml_attribute(const EsXml* document, uint32_t node, EsText name, EsText* value);
	bool es_xml_attribute_at(const EsXml* document, uint32_t node, size_t index, EsText* name, EsText* value);
	uint32_t es_xml_to_unsigned(EsText text);
	int32_t es_xml_to_integer(EsText text);
	int64_t es_xml_to_long(EsText text);
	void es_xml_add_attribute(EsXml* document, uint32_t node, EsText name, EsText value);
	void es_xml_set_attribute(EsXml* document, uint32_t node, EsText name, EsText value);
	void es_xml_prepend_comment(EsXml* document, uint32_t parent, EsText text);
	uint32_t es_xml_append(EsXml* document, uint32_t parent, EsText name);
	uint32_t es_xml_prepend(EsXml* document, uint32_t parent, EsText name);
	uint32_t es_xml_append_copy(EsXml* document, uint32_t parent, const EsXml* other, uint32_t node);
	void es_xml_remove(EsXml* document, uint32_t node);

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
		bool isAnnounced;
		EsText relay;    // of a match against a friend, or empty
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
	void es_find_core(EsText core, EsText cores, void* out, EsAppend append);

	void es_launch_emulators(void* out, EsAppend append);   // the names of those that Rust can start
	// Writes the configuration of the emulator, then gives its command. 0, or the number of an ErrorCode
	int32_t es_launch(const EsLaunch* launch, void* out, EsAddLaunchPart add);
	void es_launch_finish(const EsLaunch* launch);   // when the emulator has stopped

	// JSON documents. A value is named by its number, that lives as long as the document: 0 is the one that
	// contains all the others.
	struct EsJson;

	enum EsJsonKind : uint8_t
	{
		ES_JSON_NULL,
		ES_JSON_BOOL,
		ES_JSON_INTEGER,
		ES_JSON_LARGE,   // a whole number too large for int64_t
		ES_JSON_FLOAT,
		ES_JSON_TEXT,
		ES_JSON_ARRAY,
		ES_JSON_OBJECT
	};

	EsJson* es_json_new();
	EsJson* es_json_parse(EsText text, EsText* error);   // null if it fails
	void es_json_close(EsJson* json);
	EsJsonKind es_json_kind(const EsJson* json, size_t node);
	int64_t es_json_integer(const EsJson* json, size_t node);   // also for a bool
	double es_json_float(const EsJson* json, size_t node);
	EsText es_json_text(const EsJson* json, size_t node);   // valid until the document is changed
	EsText es_json_name(const EsJson* json, size_t node);
	size_t es_json_count(const EsJson* json, size_t node);
	size_t es_json_child(const EsJson* json, size_t node, size_t index);
	size_t es_json_find(const EsJson* json, size_t node, EsText name);   // 0 when it is missing
	size_t es_json_get_or_add(EsJson* json, size_t node, EsText name);
	size_t es_json_push(EsJson* json, size_t node);
	void es_json_set_bool(EsJson* json, size_t node, bool value);
	void es_json_set_integer(EsJson* json, size_t node, int64_t value);
	void es_json_set_text(EsJson* json, size_t node, EsText text);
	void es_json_set_array(EsJson* json, size_t node);
	void es_json_set_object(EsJson* json, size_t node);
	void es_json_to_text(const EsJson* json, size_t node, int32_t indent, void* out, EsAppend append);   // -1: on one line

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
	void es_steam_items_request(EsIds ids, EsText language, void* out, EsAppend append);
	void es_steam_games(EsText json, EsIds ids, void* out, EsAddSteamGame add);

	// A picture is 0 for a cover, 1 for a logo, 2 for a fan art
	EsText es_steam_grid_key(EsText key);   // a part of the given text
	void es_steam_grid_path(uint8_t picture, EsText game, void* out, EsAppend append);
	void es_steam_grid_image(EsText json, uint8_t picture, void* out, EsAppend append);
	void es_steam_grid_name(EsText json, void* out, EsAppend append);
	void es_steam_grid_search(EsText json, EsText title, bool keepsOthers, size_t count, void* out, EsAddNamedId add);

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
	void es_games_db_ids(EsText json, void* out, EsAddCodes add);
	void es_games_db_games(EsText json, const EsGamesDbNames* names, void* out, EsAddGamesDbGame add);
	void es_games_db_images(EsText json, int32_t id, void* out, EsAddPicture add);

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
	void es_hfs_db_games(EsText json, EsText language, void* out, EsAddHfsDbGame add);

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

	// The hashes of the official games of RetroAchievements, in uppercase, with the numbers of the games
	void es_achievements_hashes(EsText official, EsText library, void* out, EsAddNamedId add);

	// The synchronization with RomM
	void es_romm_server(EsText url, void* out, EsAppend append);
	void es_romm_resource(EsText url, void* out, EsAppend append);   // nothing if it is not on the server
	EsText es_romm_resource_key(EsText url);   // a part of the address
	void es_romm_escape(EsText text, void* out, EsAppend append);
	int64_t es_romm_seconds(EsText date);   // since 1970, or -1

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
	void es_bluetooth_xml(const EsBluetoothDevice* device, EsText status, void* out, EsAppend append);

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
		EsText home;   // empty if new systems must not have a folder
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
	// Gives the states to move so that their slots follow each other, in the order to do it. None replaces another
	void es_state_renumber(EsStateSlots slots, int32_t first, void* out, void (*change)(void* out, size_t state, int32_t slot));

	// The mix of the music and of the sounds. The samples go by pairs, left and right, at 48,000 Hz
	struct EsSamples
	{
		const float* items;
		size_t count;
	};

	// How loud the music is while it starts or stops
	struct EsFade
	{
		float gain;
		float step;     // 0 when the gain does not change
		bool is_last;   // whether the music ends once it is silent
	};

	EsFade es_sound_start(int32_t milliseconds);
	void es_sound_stop(EsFade* fade, int32_t milliseconds);
	bool es_sound_add_music(float* out, size_t count, EsSamples music, float volume, EsFade* fade);   // false once it has ended
	size_t es_sound_add(float* out, size_t count, EsSamples sound, size_t position);                  // gives the new position
	void es_sound_limit(float* out, size_t count);
	float es_sound_volume(int32_t setting);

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
	bool es_rect_overlaps(const EsRect* rect, const EsRect* other);
	EsRect es_screen_clip(const EsScreen* screen, EsRect rect, const EsRect* parent);   // parent can be null
	EsRect es_screen_in_margins(const EsScreen* screen, EsRect rect);
	bool es_screen_shows(const EsScreen* screen, const float place[4], const EsRect* clip);   // clip can be null
	void es_screen_from_window(const EsScreen* screen, int32_t* x, int32_t* y);
	EsText es_screen_shape(int32_t width, int32_t height);   // as "16/9"
	float es_screen_font_scale(float chosen, int32_t width, int32_t height);   // chosen: 0 if the user did not choose
	void es_round_rect(const float place[4], float radius, void* out, void (*add)(void* out, float x, float y));

	// The size of the pictures and of the drawings (SVG), with the shape of what they show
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
	EsArea es_drawing_size(EsArea own, const EsArea* asked, const EsPictureLimit* limit);   // null: nothing was asked, no limit
	EsPixels es_drawing_pixels(EsArea own, EsArea size, const EsPictureLimit* limit, EsPixels screen);

	// The pictures on the screen. own: the size in the file, zero until it is read
	size_t es_texture_bytes(EsPixels size, bool has_smaller_copies);
	bool es_texture_takes_limit(EsArea own, EsPictureLimit limit, EsPictureLimit new_limit);   // only a larger one
	bool es_texture_has_enough_pixels(EsPixels size, EsArea own, EsPictureLimit limit);
	bool es_texture_uses_limit(EsPictureLimit limit, EsPixels screen);
	// Whether it is to be read again to be shown in the size asked: the next size or the limit is then changed
	bool es_texture_grow_drawing(EsArea size, EsArea asked, EsArea* next);
	bool es_texture_grow_picture(EsPixels size, EsArea own, EsArea asked, EsPixels screen, EsPictureLimit* limit);

	// Pixels of 4 bytes
	void es_picture_flip(uint8_t* pixels, size_t width, size_t height);
	void es_pixels_change(uint8_t* pixels, size_t count, const uint8_t table[256]);
	bool es_is_png(EsText file);
	int32_t es_png_colors(EsText file, uint8_t table[256]);   // 1: to change with the table, 0: right as they are, -1: a table is not enough

	// The lists of The Bezel Project. The texts are only valid during the call
	struct EsBezelSystem
	{
		EsText name;
		EsText repository;
		EsText folder;
		EsText bezel;
	};

	void es_bezel_systems(EsText list, void* out, void (*add)(void* out, const EsBezelSystem* system));
	void es_bezel_index(EsText list, void* out, void (*add)(void* out, EsText md5, EsText file));
	void es_bezel_key(EsText file, void* out, EsAppend append);
	void es_bezel_escape(EsText name, void* out, EsAppend append);
	void es_bezel_address(EsText repository, EsText folder, EsText file, void* out, EsAppend append);
	bool es_bezel_is_ignored(EsText file);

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

	void es_romm_bios_report(EsTexts lines, void* out, void (*add)(void* out, const EsRommMissing* missing));
	size_t es_romm_bios_find(const EsRommMissing* missing, EsRommFirmwares firmware);   // the count if there is none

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
	bool es_romm_save_pack(EsTexts names, EsTexts paths, void* out, EsAppend append);   // false if one cannot be read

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

	bool es_release_read(EsText json, const EsReleaseReader* reader);
	int32_t es_version_compare(EsText a, EsText b);   // less than 0 when a is before b

	// The challenges. The definitions stay valid until es_challenge_close; the other texts, only during the call
	struct EsChallenge;
	struct EsChallengeWatch;

	struct EsChallengeInfo
	{
		EsText id;
		EsText name;
		EsText description;
		EsText system;
		EsText core;
		EsText end;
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
	EsChallengeWatch* es_challenge_watch(const EsChallenge* challenge, uint16_t port, EsScores scores, EsText started, EsText continued, EsText rank);
	EsChallengeSession es_challenge_finish(EsChallengeWatch* watch, const EsChallenge* challenge, EsText history);
	void es_challenge_abandon(EsChallengeWatch* watch);   // when the game did not start: nothing is written
	void es_challenge_runs(EsText history, EsText id, void* out, EsAddChallengeRun add);
	bool es_challenge_sent(EsText history, EsText key);
	bool es_challenge_scores(EsText json, void* out, EsAddChallengeScore add);

	// Who the player is online: a secret key, the friend code made from it, and a name. They give nothing when it is wrong.
	void es_online_new_key(void* out, EsAppend append);
	void es_online_code(EsText key, void* out, EsAppend append);
	void es_online_read_key(EsText typed, void* out, EsAppend append);   // as es_online_new_key writes it
	void es_online_forget(EsText key, void* out, EsAppend append);       // what to send so that the server removes the player
	void es_online_name(EsText typed, void* out, EsAppend append);

	// The matches between two players. The definitions stay valid until es_versus_close; the other texts, only during the call
	struct EsVersus;
	struct EsVersusWatch;
	struct EsVersusBridge;

	struct EsVersusInfo
	{
		EsText id;
		EsText name;
		EsText system;
		EsText core;
		EsText bios;   // the archive of the machine, without extension, or nothing
		bool isCoop;   // both players are on the same side: nobody wins
	};

	enum class EsVersusFiles : uint8_t
	{
		Right,
		Damaged,
		Different,
		NoBios
	};

	// Short sums of the game and of the core
	struct EsVersusPrints
	{
		uint16_t game;
		uint16_t core;
	};

	struct EsVersusRoom
	{
		EsText host;
		EsText game;
		EsText address;
		EsText session;   // of the relay, or nothing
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
	void es_versus_new_code(void* out, EsAppend append);
	void es_versus_read_code(EsText typed, void* out, EsAppend append);   // the code, then its password, or nothing
	bool es_versus_prints(EsText game, EsText core, EsVersusPrints* prints);
	void es_versus_host_name(EsText player, EsText code, EsVersusPrints prints, void* out, EsAppend append);
	bool es_versus_find(EsText lobby, EsText code, void* out, EsAddVersusRoom add);
	void es_versus_find_near(EsText code, void* out, EsAddVersusRoom add);   // takes about one second
	// "side" is 0 for the player on the left. Null when it cannot start
	EsVersusWatch* es_versus_watch(const EsVersus* versus, uint16_t port, size_t side, EsText started, EsText won, EsText lost, EsText draw);
	EsVersusScore es_versus_finish(EsVersusWatch* watch);
	// Gives the password to the host in place of RetroArch, which must join "port" on this computer. Null when it cannot
	EsVersusBridge* es_versus_open_bridge(EsText address, uint16_t hostPort, bool relay, EsText password, uint16_t* port);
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
}

#endif   // ES_RUST_H
