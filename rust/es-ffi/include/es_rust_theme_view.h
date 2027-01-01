#pragma once
#ifndef ES_RUST_THEME_VIEW_H
#define ES_RUST_THEME_VIEW_H

// Lookup rules for the views and elements of the themes (es-utils/src/theme_view.rs).
// The views, their elements and the components stay in C++.

#include "es_rust_text.h"

extern "C"
{
	// The base type of a view, or nothing when the view does not exist
	void es_theme_view_base_type(bool exists, EsText baseType, void* out, EsAppend append);

	// Receives the name of a view to translate, and gives the translated text through append
	typedef void (*EsThemeTranslate)(void* context, EsText view, void* out, EsAppend append);
	// The display name of a view: its own name, or the translated view name when it has none,
	// or the view name when the view does not exist
	void es_theme_view_display_name(bool exists, EsText view, EsText displayName, void* context, EsThemeTranslate translate, void* out, EsAppend append);

	// True when the view exists and is a custom view
	bool es_theme_view_is_custom(bool exists, bool isCustom);

	enum class EsThemeElementOutcome : uint8_t
	{
		NotFound,
		Mismatch,
		Match,
	};
	// What a lookup of an element gives. An empty expected type matches any actual type
	EsThemeElementOutcome es_theme_element_lookup(bool found, EsText actualType, EsText expectedType);
	// Whether an element has the expected type, compared byte for byte
	bool es_theme_type_matches(EsText actualType, EsText expectedType);

	enum class EsThemeComponentKind : uint8_t
	{
		Unknown,
		Component,
		Image,
		Text,
		NinePatch,
		Video,
		ScreenShader,
		StackPanel,
		Clock,
		NetworkIcon,
		BatteryIcon,
		BatteryText,
		WebImage,
		Rating,
		Rectangle,
	};
	// The component that an extra element of this type makes
	EsThemeComponentKind es_theme_component_kind(EsText type);

	// Whether an extra element is imported by the type (ThemeData::ExtraImportType).
	// hasStoryboard is asked for an activation event only when the type needs it
	bool es_theme_extra_included(int32_t extra, uint32_t type, const void* element, bool (*hasStoryboard)(const void* element, EsText event));
}

#endif   // ES_RUST_THEME_VIEW_H
