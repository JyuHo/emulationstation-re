#pragma once
#ifndef ES_RUST_FONTS_H
#define ES_RUST_FONTS_H

// The part of es_rust.h for the fonts and the texts on the screen, see resources/Font.h.

#include "es_rust.h"

extern "C"
{
	// A letter that a font has drawn, valid until its next one
	struct EsFontLetter
	{
		int32_t width;
		int32_t height;
		float bearing[2];   // from where it is written to its left and to its top
		float advance;
		const uint8_t* pixels;
		int32_t pitch;   // the bytes from a row to the next one
		bool isBlack;    // 8 pixels in each byte, instead of one
	};
	struct EsJoinedLetter
	{
		uint32_t index;
		float advance;
		float offset[2];
	};
	using EsAddJoined = void (*)(void* out, const EsJoinedLetter* letter);
	struct EsFontLook
	{
		const void* shader;   // Renderer::ShaderInfo, or null
		int32_t outline;      // what is around the letters, in this width. -1: the letters
		uint32_t outlineColor;
	};

	// What the fonts ask, in the thread that uses them
	struct EsFontFunctions
	{
		// An open font. Its file is valid until it is closed
		void* (*open)(const uint8_t* file, size_t length, int32_t size);
		void (*close)(void* face);
		uint32_t (*index)(void* face, uint32_t letter);   // 0: it does not have it
		bool (*drawLetter)(void* face, uint32_t index, EsFontLetter* out);
		float (*kerning)(void* face, uint32_t before, uint32_t index);
		void (*join)(void* face, EsText line, void* out, EsAddJoined add);   // null: the letters are never joined
		bool (*fromRight)(EsText text, void* out, EsAppend append);          // false: the language is read from the left

		void (*read)(EsText path, void* out, EsAppend append);
		bool (*hasFile)(EsText path);
		void (*folders)(void* out, EsAppend add);   // those of the files of ES
		void* (*picture)(EsText path, float (*size)[2]);
		void (*freePicture)(void* picture);
		int32_t (*screenWidth)();
		bool (*isBetweenPixels)();
		void (*error)(EsText line);

		uint32_t (*create)(int32_t side);   // 0: not enough memory
		void (*update)(uint32_t id, const int32_t (*place)[4], const uint8_t* pixels);
		void (*destroy)(uint32_t id);
		void (*bind)(uint32_t id);
		void (*setMatrix)(const float (*matrix)[16]);
		void (*draw)(EsVertex* letters, size_t count, const EsFontLook* look, bool isChanged);
		void (*drawPicture)(void* picture, EsVertex (*corners)[4]);
	};

	// What all the fonts share, that is never closed
	struct EsFonts;
	EsFonts* es_fonts_open(const EsFontFunctions* functions);
	void es_fonts_find_pictures(const EsFonts* fonts);   // that the theme draws instead of some letters

	struct EsFont;
	EsFont* es_font_open(const EsFonts* fonts, EsText path, int32_t size);
	EsFont* es_font_share(const EsFonts* fonts, EsText path, int32_t size, int32_t drawn);   // the one that is already open, or a new one. drawn: the size of its letters
	// null does nothing
	void es_font_close(EsFont* font);
	bool es_font_is_same(const EsFont* font, const EsFont* other);
	void es_fonts_unload_all(const EsFonts* fonts);   // the graphics card is for another program, or its context is made again
	void es_fonts_reload_all(const EsFonts* fonts);   // those that were loaded then
	void es_fonts_keep_once(const EsFonts* fonts, const EsFont* font);   // it stays there the next time
	size_t es_fonts_memory(const EsFonts* fonts);   // in bytes
	bool es_font_unload(EsFont* font);   // whether it was loaded
	void es_font_reload(EsFont* font);
	size_t es_font_memory(const EsFont* font);
	float es_font_line(const EsFont* font, float spacing);   // the height of a line
	float es_font_letter_height(EsFont* font);

	// line: the height of a line, from the one of the letters. letters: what is added between two letters
	struct EsTextSize
	{
		float width;
		float height;
	};
	EsTextSize es_font_text_size(EsFont* font, EsText text, float line, float letters);
	void es_font_wrap(EsFont* font, EsText text, float width, float letters, void* out, EsAppend append);   // adds new lines so that it fits
	EsTextSize es_font_cursor_place(EsFont* font, EsText text, size_t cursor, float width, float line, float letters);   // once the text is cut
	void es_text_from_right(EsText text, void* out, EsAppend append);   // the letters read from the right, in the order they are drawn

	// A text that is written once, and drawn many times
	struct EsTextStyle
	{
		float place[2];
		float width;   // of the lines, or 0 if they are not aligned
		float line;
		float letters;
		uint32_t color;
		uint8_t alignment;   // Alignment of Font.h
	};
	struct EsTextGlow
	{
		uint32_t size;
		uint32_t color;
		float offset[2];
		uint8_t opacity;   // the one of the text
	};
	struct EsDrawnText;
	EsDrawnText* es_font_write(EsFont* font, EsText text, const EsTextStyle* style);
	// null does nothing
	void es_drawn_text_close(EsDrawnText* text);
	EsTextSize es_drawn_text_size(const EsDrawnText* text);
	void es_drawn_text_set_color(EsDrawnText* text, uint32_t color, const uint32_t* inBrackets);   // null: the same color
	void es_drawn_text_draw(EsDrawnText* text, const void* shader, bool isChanged);
	void es_drawn_text_draw_at(EsDrawnText* text, const float (*matrix)[16], const EsTextGlow* glow, const void* shader);
	void es_drawn_text_draw_gradient(const EsDrawnText* text, uint32_t top, uint32_t bottom);
}

#endif // ES_RUST_FONTS_H
