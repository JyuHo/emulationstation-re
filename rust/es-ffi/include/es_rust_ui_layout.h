#pragma once
#ifndef ES_RUST_UI_LAYOUT_H
#define ES_RUST_UI_LAYOUT_H

// Part of es_rust.h: the layout of the dialogs and the small shared rules of the interface
// (es-utils/src/ui_layout.rs).

#include "es_rust_text.h"

struct EsUiPlacement
{
	float width;
	float height;
	float x;
	float y;
};

struct EsUiSlide
{
	float fromX;
	float fromY;
	float toX;
	float toY;
};

struct EsUiFileBrowserLayout
{
	float width;
	float height;
	float x;
	float y;
	bool setPosition;
};

struct EsUiEcoMode
{
	int32_t fpsLimit;
	bool videoPreviews;
};

extern "C"
{
	float es_ui_wide_dialog_width(float screenWidth, float screenHeight);
	EsUiPlacement es_ui_wide_dialog_placement(float screenWidth, float screenHeight, float heightRatio, bool fullScreen);
	EsUiPlacement es_ui_menu_placement(float screenWidth, float screenHeight, float width, float height, bool fullScreen);
	EsUiSlide es_ui_menu_slide(float screenWidth, float screenHeight, float width, float height, bool fullScreen);
	EsUiFileBrowserLayout es_ui_file_browser_layout(float screenWidth, float screenHeight, float width, bool fullScreen);
	EsUiPlacement es_ui_meta_data_placement(float screenWidth, float screenHeight, bool fullScreen);
	void es_ui_input_text_shown(EsText value, bool password, void* out, EsAppend append);
	void es_ui_input_text_edited(EsText value, bool password, void* out, EsAppend append);
	void es_ui_input_text_sized(EsText text, void* out, EsAppend append);
	EsUiEcoMode es_ui_eco_mode(bool isEco);
	bool es_network_connected(EsText ip);
}

#endif   // ES_RUST_UI_LAYOUT_H
