#pragma once
#ifndef ES_RUST_TEXT_H
#define ES_RUST_TEXT_H

// The part of es_rust.h that almost every file needs. A change here rebuilds all of ES.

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
	// lines: TextComponent::MultiLineType. inside: the height without the padding, and line the one of a line
	bool es_text_has_lines(uint8_t lines, bool movesSideways, float height, int32_t inside, float line);
	// Gives the first line, where "..." replaces what does not fit if it is cut. True if it is larger than width
	bool es_text_one_line(EsText text, int32_t width, bool isCut, void* font, float (*measure)(void* font, EsText text), void* out, EsAppend append);
	int32_t es_text_whole_lines(int32_t height, float line);   // the height of the lines that are whole

	// A long text that moves. The times are in milliseconds
	struct EsMoving
	{
		int32_t offset;
		int32_t second;   // the offset of the copy that follows a line, or the time the lines have spent at their end
		int32_t time;
	};
	struct EsMovingLine
	{
		float length;
		float room;
		float letters;   // the width of the letters of the font: it gives the speed
		float delay;     // before it moves
	};
	void es_moving_go_around(EsMoving* moving, int32_t elapsed, const EsMovingLine* line);
	void es_moving_go_down(EsMoving* moving, int32_t elapsed, int32_t length, int32_t room, int32_t delay, int32_t speed);   // speed: the time for a pixel
	EsMoving es_moving_start(int32_t delay, int32_t speed);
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
}

#endif   // ES_RUST_TEXT_H
