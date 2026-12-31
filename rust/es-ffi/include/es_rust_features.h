#pragma once
#ifndef ES_RUST_FEATURES_H
#define ES_RUST_FEATURES_H

// Part of es_rust.h: the options of the emulators in the menus (es-utils/src/feature_rows.rs).

#include "es_rust_theme_files.h"

// How an option is changed, by its preset in es_features.cfg
enum class EsFeatureControl : uint8_t
{
	Choice,   // one of the choices of the file
	Hidden,
	Text,
	Password,
	Image,
	Video,
	Folder,
	Document,
	File,
	Switch,
	SwitchAuto,
	SwitchOn,         // on, unless the user turns it off
	SwitchReversed,   // on when the emulator has the option off
	Slider,
	SliderAuto,
	Shaders,
	VideoFilters,
	Decorations,
	VideoModes,
	Runners,
};

extern "C"
{
	EsFeatureControl es_feature_control(EsText preset);
	bool es_feature_is_on(EsFeatureControl control, EsText value);
	EsText es_feature_switch_value(EsFeatureControl control, bool isOn, bool isAuto);   // to write in the settings
	int32_t es_feature_shown_as(EsText preset, EsText value);                           // 1 for on, 0 for off, -1 for the value itself

	struct EsFeatureSlider
	{
		float from;
		float to;
		float step;
		float usual;     // the value when the user chose none
		EsText suffix;   // a part of the parameters
	};
	EsFeatureSlider es_feature_slider(EsText parameters, bool hasAuto);
	bool es_feature_video_mode(EsText mode, EsText* id, EsText* name);   // the parts of the mode, false if it is empty

	// The name of the setting of an option, then the value that it takes from the system or from the global options
	void es_feature_setting(EsText config, EsText option, void* out, EsAppend append);
	void es_feature_inherited(EsText setting, EsText value, EsGetSetting get, void* out, EsAppend append);

	// A submenu summary: one line for each option that has a stored value. "name" is already translated.
	struct EsFeatureSummaryChoice
	{
		EsText name;
		EsText value;
	};
	struct EsFeatureSummaryItem
	{
		EsText name;
		EsText value;
		EsText preset;
		const EsFeatureSummaryChoice* choices;
		size_t choiceCount;
	};
	void es_feature_summary(EsText config, const EsFeatureSummaryItem* items, size_t count, EsGetSetting get, EsText on, EsText off, void* out, EsAppend append);
	// The name of the option " current " is already translated
	void es_feature_description(EsText initial, EsText inherited, EsText displayName, EsText current, void* out, EsAppend append);

	// The layout of the page of the features: the group titles and the options or submenus in order
	struct EsFeatureInfo
	{
		EsText group;
		EsText submenu;
		EsText preset;
	};
	enum class EsFeatureLayoutKind : uint8_t
	{
		Group,
		Item,
		Submenu,
	};
	struct EsFeatureLayoutRow
	{
		EsFeatureLayoutKind kind;
		bool hasTitle;
		bool isDefault;   // the title is the default group of the page
		EsText title;
		size_t index;   // of an Item
		const size_t* items;   // of a Submenu
		size_t itemCount;
	};
	void es_feature_layout(const EsFeatureInfo* features, size_t count, EsText defaultGroup, bool defaultOnlyIfNotFirst, void* context, void (*add)(void* context, const EsFeatureLayoutRow* row));
}

#endif   // ES_RUST_FEATURES_H
