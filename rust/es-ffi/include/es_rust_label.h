#pragma once
#ifndef ES_RUST_LABEL_H
#define ES_RUST_LABEL_H

// The texts of the themes and the menus, that are written in Rust (es-utils/src/label.rs)

#include "es_rust.h"
#include "es_rust_widget.h"

extern "C"
{
	// How a text that is too long moves
	enum EsTextScroll : uint8_t
	{
		ES_SCROLL_NONE,
		ES_SCROLL_SIDEWAYS,
		ES_SCROLL_DOWN
	};

	// What is asked for a text. After a change of its place or of its font, call es_label_forget_length
	struct EsTextOptions
	{
		float glowOffset[2];
		float reflection[2];   // how far it is seen, at its top and at its bottom
		uint32_t color;
		uint32_t background;
		uint32_t glowColor;
		uint32_t glowSize;
		int32_t delay;   // before it moves, then for a pixel, in milliseconds
		int32_t speed;
		float lineSpacing;
		float letterSpacing;
		int8_t horizontal;   // -1 for the start, 0 for the middle and 1 for the end
		int8_t vertical;
		EsTextScroll scroll;
		uint8_t lines;   // TextComponent::MultiLineType
		bool hasBackground;
		bool isUppercase;
		bool reflectsOnFrame;   // the reflection starts at the end of the component
		bool isExtra;           // a theme has added it
	};

	// What only the texts draw. The context is the one of the canvas
	struct EsTextCanvas
	{
		bool (*size)(void* context, float out[3]);                                      // of the text, then the height of a line. False if there is no text
		void (*draw)(void* context, const float transform[16], const int32_t* scroll);   // how far it has gone down and the height of its place, or null
		void (*reflection)(void* context, const uint32_t colors[2]);                     // from the last matrix: its top, then its bottom
		void (*pushArea)(void* context, EsRect area);                                    // keeps what follows in this part of the screen
		void (*popArea)(void* context);
	};

	struct EsLabelFont
	{
		void* context;
		float (*letters)(void* context);                 // their width
		float (*length)(void* context, bool hasLines);   // the width of the text, or its height once it is cut in lines
	};

	// Makes a text of a component. The options are valid as long as the component is
	EsTextOptions* es_label_init(EsComponent* component);
	void es_label_forget_length(EsComponent* label);
	void es_label_wait(EsComponent* label, bool hasText);      // again before it moves
	void es_label_restart(EsComponent* label, bool hasText);   // from its start
	void es_label_go_on(EsComponent* label, int32_t elapsed, const EsLabelFont* font);
}

#endif   // ES_RUST_LABEL_H
