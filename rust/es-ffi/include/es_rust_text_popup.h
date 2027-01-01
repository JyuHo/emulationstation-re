#pragma once
#ifndef ES_RUST_TEXT_POPUP_H
#define ES_RUST_TEXT_POPUP_H

// Part of es_rust.h: the text input popup and its keyboard on the screen (es-utils/src/text_popup.rs).

#include "es_rust_menu.h"
#include "es_rust_text.h"

extern "C"
{
	struct EsTextPopupLayout
	{
		float textHeight;
		float size[2];
		float position[2];
	};
	EsTextPopupLayout es_text_popup_layout(EsMenuScreen screen, float titleHeight, float lineHeight, float buttonsHeight, bool isMultiLine);

	struct EsTextPopupResize
	{
		float textWidth;
		float titleRow;
		float buttonsRow;
	};
	EsTextPopupResize es_text_popup_resize(float width, float height, float titleHeight, float buttonsHeight);
	bool es_text_popup_closes_on_back(bool isBack, int32_t value);

	struct EsTextPopupOskLayout
	{
		float paddingX;
		float paddingY;
		float textWidth;
		float titleRow;
		float textRow;
	};
	EsTextPopupOskLayout es_text_popup_osk_layout(int32_t screenWidth, float windowWidth, float titleHeight, float textHeight);

	struct EsTextPopupOskKeyboard
	{
		float width;
		float height;
		float x;
		float y;
	};
	EsTextPopupOskKeyboard es_text_popup_osk_keyboard(int32_t screenWidth, float windowWidth, float keyboardHeight, float keyboardY);

	struct EsTextPopupPress
	{
		bool isKeyboard;
		bool isEscape;
		int32_t value;
		bool isStart;
		bool isBack;
		bool isPageUp;
		bool isPageDown;
		bool isY;
		bool isX;
		bool hasOk;
	};
	struct EsTextPopupAction
	{
		bool isUsed;
		bool accepts;
		bool resets;
		bool deletes;
		bool spaces;
		bool shifts;
	};
	EsTextPopupAction es_text_popup_keyboard_input(EsTextPopupPress press);

	enum class EsTextPopupTarget : uint8_t
	{
		None,
		Text,
		Keyboard,
		KeyboardCursor,
	};
	struct EsTextPopupNavPress
	{
		bool isDown;
		bool isUp;
		bool isLeft;
		bool isRight;
		bool isKeyboardSelected;
		int32_t cursorX;
		int32_t cursorY;
		int32_t columns;
	};
	struct EsTextPopupNavigation
	{
		EsTextPopupTarget target;
		int32_t cursor[2];
	};
	EsTextPopupNavigation es_text_popup_navigate(EsTextPopupNavPress press);

	struct EsTextPopupFinish
	{
		float position[2];
		bool animates;
	};
	EsTextPopupFinish es_text_popup_finish(EsMenuScreen screen, const float size[2], bool isMultiLine);

	enum class EsTextPopupPrompt : uint8_t
	{
		Back,
		Reset,
		Shift,
		Ok,
		Space,
		Delete,
	};
	void es_text_popup_help_prompts(bool isKeyboard, bool hasOk, void* out, void (*add)(void* out, EsTextPopupPrompt prompt));
}

#endif   // ES_RUST_TEXT_POPUP_H
