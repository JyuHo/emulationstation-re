#pragma once
#ifndef ES_RUST_CONTROLS_H
#define ES_RUST_CONTROLS_H

// Part of es_rust.h: the switches, the sliders and the buttons of the menus, that are components written in Rust.

#include "es_rust_widget.h"

extern "C"
{
	struct EsFont;

	// A choice between yes, no, and sometimes what the emulator wants (es-utils/src/switch_widget.rs)
	struct EsSwitch
	{
		bool isOn;
		bool hasAuto;
		bool isAuto;
	};
	struct EsSwitchLook
	{
		EsText on;   // the pictures, or empty if there are none
		EsText off;
		EsText automatic;
		uint32_t color;
		float height;
		bool isMirrored;   // the language is read from the right
	};
	enum EsPress : uint8_t
	{
		ES_PRESS_OK,
		ES_PRESS_LEFT,
		ES_PRESS_RIGHT
	};
	void es_switch_init(EsComponent* component, const EsTextures* textures, const EsSwitchLook* look, EsSwitch now);
	EsSwitch es_switch_get(EsComponent* component);
	void es_switch_set(EsComponent* component, EsSwitch now);
	void es_switch_start(EsComponent* component, bool isOn);       // the choice that is already in the settings
	bool es_switch_press(EsComponent* component, EsPress press);   // false if it is already at the end
	bool es_switch_is_changed(EsComponent* component);             // since es_switch_start
	void es_switch_size(EsComponent* component, float out[2]);     // the one of its picture
	void es_switch_fit(EsComponent* component);                    // when its size changes
	void es_switch_set_color(EsComponent* component, uint32_t color);

	// A value between two others. Before min, it can be left to the emulator (es-utils/src/slider_widget.rs)
	struct EsSlider
	{
		float min;
		float max;
		float step;
		float value;
		bool hasAuto;
	};
	void es_slider_init(EsComponent* component, const EsTextures* textures, const EsSlider* slider, EsText suffix, EsText knob, uint32_t color);   // knob: its picture
	float es_slider_value(EsComponent* component);
	bool es_slider_is_auto(EsComponent* component);                   // the value is left to the emulator
	void es_slider_fit(EsComponent* component, const EsFont* font);   // when its size changes. font: in the new size
	bool es_slider_set(EsComponent* component, float value);          // takes the nearest value there is. False if it is the same one
	void es_slider_set_auto(EsComponent* component, bool isAuto);
	void es_slider_set_color(EsComponent* component, uint32_t color);
	bool es_slider_press(EsComponent* component, bool isRight, bool* isChanged);   // false if there is nothing on this side
	void es_slider_release(EsComponent* component);
	bool es_slider_elapse(EsComponent* component, int32_t elapsed);   // while a button is kept. True at each change: call it again with 0
	bool es_slider_drag(EsComponent* component, int32_t x);           // the pointer, from the left of the slider. False if the value is the same
	bool es_slider_knob(EsComponent* component, float out[4]);        // where the knob is in the slider. False if there is none
	void es_slider_text(EsComponent* component, void* out, EsAppend append);   // the value as it is shown

	// A frame with a text (es-utils/src/button_widget.rs). The colors: the usual one, then the one of the button that is selected
	struct EsButtonLook
	{
		EsText path;
		EsText filledPath;   // when it is selected
		float corner[2];
		uint32_t text[2];
		uint32_t back[2];
	};
	void es_button_init(EsComponent* component, const EsTextures* textures, const EsButtonLook* look, const EsFont* font, bool isUsable);   // isUsable: it does something
	void es_button_set_text(EsComponent* component, EsText text, float size[2]);   // gives the size it needs
	void es_button_fit(EsComponent* component);                                    // when its size or its padding changes
	void es_button_select(EsComponent* component, bool isSelected);
	void es_button_set_usable(EsComponent* component, bool isUsable);
	void es_button_set_color(EsComponent* component, const uint32_t* color);   // null: those of the theme
	void es_button_set_frame(EsComponent* component, bool hasFrame);           // even when it is not selected
	void es_button_set_pressed(EsComponent* component, bool isPressed);        // by the mouse
}

#endif // ES_RUST_CONTROLS_H
