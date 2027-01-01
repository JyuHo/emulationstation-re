#pragma once
#ifndef ES_RUST_SYSTEM_DATA_PROPERTIES_H
#define ES_RUST_SYSTEM_DATA_PROPERTIES_H

// Bindable properties of systems (es-utils/src/system_data_properties.rs).
// C++ gives the values of its objects through EsSystemPropertiesHost; Rust decides what a
// property is worth. Handles are opaque to Rust and are passed back unchanged.

#include "es_rust_text.h"

extern "C"
{
	enum EsSystemPropertyKind : uint8_t
	{
		ES_SYSTEM_PROPERTY_STRING,   // the text was given to append
		ES_SYSTEM_PROPERTY_PATH,     // the path was given to append
		ES_SYSTEM_PROPERTY_INT,
		ES_SYSTEM_PROPERTY_FLOAT,
		ES_SYSTEM_PROPERTY_BOOL,
		ES_SYSTEM_PROPERTY_BINDABLE,   // `bindable`, which can be null
		ES_SYSTEM_PROPERTY_NULL
	};

	// Result of a property lookup. A text or path is only given to `append` during the call.
	struct EsSystemProperty
	{
		uint8_t kind;   // EsSystemPropertyKind
		int32_t integer;
		double number;
		bool boolean;
		void* bindable;   // IBindable*, when kind is BINDABLE
	};

	// Boolean properties of a system, for EsSystemPropertiesHost::flag
	enum EsSystemFlag : uint8_t
	{
		ES_SYSTEM_FLAG_COLLECTION,
		ES_SYSTEM_FLAG_SHOW_CHEEVOS_ICON,
		ES_SYSTEM_FLAG_SHOW_FAVORITES_ICON,
		ES_SYSTEM_FLAG_SHOW_PARENT_FOLDER,
		ES_SYSTEM_FLAG_KEYBOARD_MAPPING,
		ES_SYSTEM_FLAG_CHEEVOS_SUPPORTED,
		ES_SYSTEM_FLAG_NETPLAY_SUPPORTED
	};

	// Numbers of GameCountInfo, for EsSystemPropertiesHost::countInfoNumber
	enum EsSystemCountNumber : uint8_t
	{
		ES_SYSTEM_COUNT_VISIBLE_GAMES,
		ES_SYSTEM_COUNT_TOTAL_GAMES,
		ES_SYSTEM_COUNT_PLAY_COUNT,
		ES_SYSTEM_COUNT_FAVORITE_COUNT,
		ES_SYSTEM_COUNT_HIDDEN_COUNT,
		ES_SYSTEM_COUNT_GAMES_PLAYED
	};

	// Texts of GameCountInfo, for EsSystemPropertiesHost::countInfoText
	enum EsSystemCountText : uint8_t
	{
		ES_SYSTEM_COUNT_MOST_PLAYED,
		ES_SYSTEM_COUNT_LAST_PLAYED_DATE
	};

	// State of the theme logo of a system, for EsSystemPropertiesHost::themeLogo
	enum EsSystemThemeLogo : uint8_t
	{
		ES_SYSTEM_THEME_LOGO_NONE,      // the system has no theme
		ES_SYSTEM_THEME_LOGO_MISSING,   // a theme without a logo image path
		ES_SYSTEM_THEME_LOGO_PATH       // `out` received the path
	};

	// What the rules need from C++. A callback only uses its handles during the call and appends its
	// text before returning; it keeps neither `out` nor `append`. A text passed in is only valid during
	// the call. The results are the same: es_system_property copies a string or path to `append` before
	// it returns, so C++ never keeps a pointer given by Rust.
	struct EsSystemPropertiesHost
	{
		void* context;   // given back to every callback

		// Texts and values of a system
		void (*name)(void* context, void* system, void* out, EsAppend append);
		void (*fullName)(void* context, void* system, void* out, EsAppend append);
		void (*manufacturer)(void* context, void* system, void* out, EsAppend append);
		void (*themeFolder)(void* context, void* system, void* out, EsAppend append);
		int32_t (*releaseYear)(void* context, void* system);
		void (*hardwareType)(void* context, void* system, void* out, EsAppend append);
		void (*launchCommand)(void* context, void* system, void* out, EsAppend append);
		void (*group)(void* context, void* system, void* out, EsAppend append);
		bool (*flag)(void* context, void* system, uint8_t flag);   // EsSystemFlag
		bool (*boolSetting)(void* context, void* system, EsText name);
		int32_t (*showFlags)(void* context, void* system);

		// Theme, filter index, collection bundle and groups
		uint8_t (*themeLogo)(void* context, void* system, void* out, EsAppend append);   // EsSystemThemeLogo
		void* (*filterIndex)(void* context, void* system);                               // FileFilterIndex*, or null
		bool (*filterFiltered)(void* context, void* index);
		void (*filterLabel)(void* context, void* index, void* out, EsAppend append);
		bool (*isCollectionsBundle)(void* context, void* system);
		int32_t (*rootChildCount)(void* context, void* system);
		size_t (*groupChildCount)(void* context, void* system);

		// Counts of the games of a system
		void* (*gameCountInfo)(void* context, void* system);                    // GameCountInfo*, or null
		int32_t (*countInfoNumber)(void* context, void* info, uint8_t field);   // EsSystemCountNumber
		int64_t (*countInfoPlayTime)(void* context, void* info);
		void (*countInfoText)(void* context, void* info, uint8_t field, void* out, EsAppend append);   // EsSystemCountText

		// Dates and local time formatting
		int64_t (*toTime)(void* context, EsText text);   // Utils::Time::DateTime(text).getTime()
		void (*formatLocalDate)(void* context, int64_t time, void* out, EsAppend append);

		// Bindables
		void* (*systemBindable)(void* context, void* system);   // IBindable* of the system
		void* (*randomBindable)(void* context, void* system);   // creates the BindableRandom if needed
	};

	// What a system has for this property name. Texts and paths are given to `append(out, ...)`.
	EsSystemProperty es_system_property(const EsSystemPropertiesHost* host, void* system, EsText name, void* out, EsAppend append);

	// The names of the property table, in the order of the old std::map.
	void es_system_property_names(void* out, EsAppend add);
}

#endif   // ES_RUST_SYSTEM_DATA_PROPERTIES_H
