#pragma once
#ifndef ES_RUST_KEYBOARD_PADS_H
#define ES_RUST_KEYBOARD_PADS_H

// Part of es_rust.h: a keyboard that is seen as pads (es-utils/src/keyboard_pads.rs). A tab is a player from 0, or the hotkeys.

#include "es_rust_settings_page.h"

extern "C"
{
	static constexpr size_t ES_PADS_HOTKEYS = 4;

	struct EsPads;
	EsPads* es_pads_new(EsText xml);   // the answer of keyboardToPads --get-config
	void es_pads_close(EsPads* pads);

	EsText es_pads_name(const EsPads* pads, size_t tab);   // valid until the next change, as the one below
	void es_pads_rename(EsPads* pads, size_t tab, EsText name);
	EsText es_pads_key(const EsPads* pads, size_t tab, EsText value);   // the key that does this, or nothing

	struct EsPadsAssigned
	{
		bool isTaken;   // the key was used by another player
		bool isMoved;   // it was on another row of the page
	};
	EsPadsAssigned es_pads_assign(EsPads* pads, size_t tab, EsText value, EsText name);   // no name: takes the key out

	struct EsPadsButton
	{
		EsText value;
		EsText label;   // to translate with the context "joystick". Empty: ES does not know it
		EsText picture;
	};
	void es_pads_rows(const EsPads* pads, size_t tab, void* context, void (*add)(void* context, const EsPadsButton* button));
	EsRowLabel es_pads_hotkey(EsText name);   // empty if ES does not know it

	struct EsPadsMissing
	{
		size_t names;   // players with keys but without a name
		size_t keys;
	};
	EsPadsMissing es_pads_missing(const EsPads* pads);
	void es_pads_commands(const EsPads* pads, EsText config, void* out, EsAppend add);   // one by one: they keep the pads in "config"
}

#endif   // ES_RUST_KEYBOARD_PADS_H
