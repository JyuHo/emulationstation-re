#pragma once
#ifndef ES_RUST_SETTINGS_PAGE_H
#define ES_RUST_SETTINGS_PAGE_H

// Part of es_rust.h: the rows of the pages of the settings (es-utils/src/settings_page.rs).

#include "es_rust_text.h"

extern "C"
{
	enum class EsSettingsPart : uint8_t
	{
		Interface,
		Bios,
		Savestates,
		DeveloperVideo,
		DeveloperDisplay,
		DeveloperInput,
		DeveloperSpeed,
	};
	enum class EsSettingsNeed : uint8_t   // to show a row
	{
		Nothing,
		Battery,
		BiosScript,
		GameSettingsScript,
		Computer,   // an x86-64 processor
	};
	enum class EsRowKind : uint8_t
	{
		Group,
		Entry,
		Switch,
		TextSwitch,
		List,
		Slider,
	};
	enum class EsRowStore : uint8_t   // where the value is
	{
		Bool,   // es_settings.cfg
		NotBool,
		Int,
		Float,
		Text,
		System,   // the configuration of the system
		SystemBool,
	};
	enum class EsRowAfter : uint8_t   // what to do once the value has changed
	{
		Nothing,
		VerticalSync,
		EcoMode,
		Buttons,
		Names,
		FileCache,
	};
	enum EsRowMarks : uint8_t   // what the page does when it closes, if the value has changed
	{
		ES_ROW_RELOAD_ALL = 1,
		ES_ROW_RELOAD_COLLECTIONS = 2,
		ES_ROW_RELOAD_GAMES = 4,
		ES_ROW_REBOOT = 8,
	};
	enum class EsRowAction : uint8_t
	{
		Nothing,
		Screensaver,
		MissingBios,
	};
	enum class EsRowUnknown : uint8_t   // what a list shows when the value is none of its choices
	{
		First,
		Nothing,
		Added,   // the value itself. The first choice for a negative number
	};

	struct EsRowLabel
	{
		EsText text;
		bool isTranslated;
	};
	struct EsRowChoice
	{
		EsRowLabel label;
		EsRowLabel description;
		EsText value;
	};
	struct EsSettingsRow
	{
		EsRowKind kind;
		EsRowStore store;
		EsRowAfter after;
		uint8_t marks;          // EsRowMarks
		EsRowAction action;     // of an entry
		EsRowUnknown unknown;   // of a list
		EsRowLabel label;
		EsRowLabel description;
		EsRowLabel title;   // of the choices of a list
		EsText key;
		EsText on;   // the values of a switch that is a text
		EsText off;
		EsText unit;       // of a slider
		float range[3];    // its ends and its step
		const EsRowChoice* choices;
		size_t count;
	};
	// Gives the rows of a part of a page. A row is valid during its call
	void es_settings_rows(EsSettingsPart part, void* context, bool (*has)(void* context, EsSettingsNeed need), void (*add)(void* context, const EsSettingsRow* row));
}

#endif   // ES_RUST_SETTINGS_PAGE_H
