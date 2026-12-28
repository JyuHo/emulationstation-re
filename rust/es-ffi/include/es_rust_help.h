#pragma once
#ifndef ES_RUST_HELP_H
#define ES_RUST_HELP_H

// Part of es_rust.h: the help bar at the bottom of the screen (es-utils/src/help_widget.rs).

#include "es_rust_widget.h"

extern "C"
{
	struct EsFont;

	// One prompt: the picture of its button and its text
	struct EsHelpItem
	{
		EsText icon;   // empty if there is none
		EsText text;
	};
	struct EsHelpItems
	{
		const EsHelpItem* items;
		size_t count;
	};
	struct EsHelpSetup
	{
		float screen[2];
		uint32_t iconColor;
		uint32_t textColor;
		uint32_t glowColor;
		uint32_t glowSize;
		float glowOffset[2];
		bool isRtl;
		bool showPrompts;
		bool drawClock;
		bool clock12;
	};
	struct EsHelpSize
	{
		float width;
		float height;
		size_t shown;   // the prompts that had room
		bool isActive;
	};
	void es_help_init(EsComponent* component, const EsTextures* textures);
	EsHelpSize es_help_set(EsComponent* component, const EsFont* font, const EsHelpSetup* setup, EsHelpItems items);
	float es_help_column_width(EsComponent* component, size_t column);   // of one column of the bar
	float es_help_item_width(EsComponent* component, size_t place);   // of one shown prompt, for the mouse
}

#endif   // ES_RUST_HELP_H
