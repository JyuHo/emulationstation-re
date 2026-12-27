#pragma once
#ifndef ES_RUST_MESSAGE_H
#define ES_RUST_MESSAGE_H

// Part of es_rust.h: the window of a message, with its icon and its buttons (es-utils/src/msg_box.rs).

#include "es_rust_menu.h"

extern "C"
{
	// The same as GuiMsgBoxIcon
	enum class EsMessageIcon : uint8_t
	{
		Automatic,
		Information,
		Question,
		Warning,
		Error,
	};
	struct EsMessageHints
	{
		bool isQuestion;   // there is a question mark in the text
		bool isYes;        // the first button is "yes"
		bool isOk;         // the first button is "ok"
		bool hasChoice;    // there is a second button
	};
	EsText es_message_picture(EsMessageIcon icon, EsMessageHints hints);   // empty for a plain text

	// The window: which button is pressed to go back
	struct EsMessageButtons
	{
		const bool* refuses;   // whether it is "ok" or "no"
		size_t count;
	};
	void es_message_init(EsComponent* component, EsMessageButtons buttons);
	struct EsMessagePress
	{
		bool isKeyboard;
		bool isConfigured;
		bool isDown;
		bool isPlainKey;   // return, escape or space
		bool isBack;       // the button to go back
		bool isButton;
	};
	int32_t es_message_button(EsComponent* component, EsMessagePress press);   // the one that this presses, or -1

	struct EsMessageParts
	{
		float text[2];
		float buttons[2];
		float picture;   // its width, 0 if there is none
	};
	bool es_message_is_stacked(EsMenuScreen screen, float width);   // the buttons, "width" is the one of all of them
	float es_message_width(EsMenuScreen screen, const EsMessageParts* parts, bool hasPicture);
	// Once the text has its width. "line": the least height for the text. False if the window needs the whole screen
	bool es_message_size(EsMenuScreen screen, const EsMessageParts* parts, float width, float line, float (*size)[2]);
	float es_message_whole_text(EsMenuScreen screen, float picture);   // the width of the text on the whole screen
	float es_message_picture_part(EsMenuScreen screen, float picture, float window, bool isSmall);
	float es_message_text_width(EsMenuScreen screen, float window);
}

#endif   // ES_RUST_MESSAGE_H
