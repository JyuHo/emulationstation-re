#pragma once
#ifndef ES_RUST_MULTI_LINE_ENTRY_H
#define ES_RUST_MULTI_LINE_ENTRY_H

// Part of es_rust.h: the two rows of a menu entry (es-utils/src/multi_line_entry.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsMultiLine;
	enum EsMultiLineScroll : uint8_t
	{
		ES_MULTI_LINE_SCROLL_NONE,
		ES_MULTI_LINE_SCROLL_HORIZONTAL
	};
	struct EsMultiLineLayout
	{
		float heights[2];   // of the label and of the description
		float size[2];      // width given, and height of both rows
		bool isPercent;     // the heights are parts of the height, not pixels
	};
	EsMultiLine* es_multi_line_new(bool multiLine, bool hasDescription);
	void es_multi_line_free(EsMultiLine* entry);
	void es_multi_line_set_description(EsMultiLine* entry, EsText description);
	void es_multi_line_layout(const EsMultiLine* entry, float width, float textHeight, float substringHeight, EsMultiLineLayout* out);
	// True when the rows have to be measured again. The guard stays set until es_multi_line_end_size_change
	bool es_multi_line_begin_size_change(EsMultiLine* entry, bool hasSubstring, float width);
	void es_multi_line_end_size_change(EsMultiLine* entry);
	// False when the description keeps its scrolling. Otherwise scroll is the scrolling it takes
	bool es_multi_line_focus(const EsMultiLine* entry, bool hasSubstring, bool gained, EsMultiLineScroll* scroll);
}

#endif   // ES_RUST_MULTI_LINE_ENTRY_H
