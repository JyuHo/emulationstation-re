#pragma once
#ifndef ES_RUST_THEME_MENU_H
#define ES_RUST_THEME_MENU_H

// Rules that map the optional menu elements of a theme to the fields of ThemeData::ThemeMenu
// (es-utils/src/theme_menu.rs). C++ keeps the defaults of ThemeMenu, the fonts, the shaders and
// the elements.

#include "es_rust_text.h"

extern "C"
{
	struct EsThemeVector2
	{
		float x;
		float y;
	};

	// The default font that Font::getFromTheme receives for a menu element
	enum EsThemeMenuFont : uint8_t
	{
		ES_THEME_MENU_FONT_LARGE,
		ES_THEME_MENU_FONT_SMALL,
		ES_THEME_MENU_FONT_MEDIUM,
	};

	// The text results that setText gives
	enum EsThemeMenuText : uint8_t
	{
		ES_THEME_MENU_TEXT_BACKGROUND_PATH,
		ES_THEME_MENU_TEXT_BACKGROUND_FADE_PATH,
		ES_THEME_MENU_TEXT_BACKGROUND_SCROLLBAR_ALIGNMENT,
		ES_THEME_MENU_TEXT_BACKGROUND_FADE_SHADER_PATH,
		ES_THEME_MENU_TEXT_BACKGROUND_MENU_SHADER_PATH,
		ES_THEME_MENU_TEXT_BUTTON_PATH,
		ES_THEME_MENU_TEXT_BUTTON_FILLED_PATH,
		ES_THEME_MENU_TEXT_ICON_ON,
		ES_THEME_MENU_TEXT_ICON_OFF,
		ES_THEME_MENU_TEXT_ICON_KNOB,
		ES_THEME_MENU_TEXT_ICON_TEXTINPUT,
		ES_THEME_MENU_TEXT_ICON_TEXTINPUT_ACTIVE,
		ES_THEME_MENU_TEXT_ICON_ONOFFAUTO,
		ES_THEME_MENU_TEXT_COUNT,
	};

	// What the rules ask of C++. `element` is a ThemeElement*, or null. The callbacks must not throw.
	struct EsThemeMenuHost
	{
		void* context;
		// ThemeData::getElement(view, name, expectedType)
		const void* (*element)(void* context, EsText view, EsText name, EsText expectedType);
		bool (*has)(void* context, const void* element, EsText name);                // ThemeElement::has
		EsText (*string)(void* context, const void* element, EsText name);           // get<std::string> (valid during the call)
		uint32_t (*color)(void* context, const void* element, EsText name);          // get<unsigned int>
		float (*number)(void* context, const void* element, EsText name);            // get<float>
		bool (*boolean)(void* context, const void* element, EsText name);            // get<bool>
		EsThemeVector2 (*corner)(void* context, const void* element, EsText name);   // get<Vector2f>
		// Each property in map order, with Property::s
		void (*properties)(void* context, const void* element, void* out, void (*add)(void* out, EsText name, EsText text));
		bool (*exists)(void* context, EsText path);   // ResourceManager::fileExists
		// Font::getFromTheme(element, ThemeFlags::ALL, Font::get(size), true); gives a handle of the host
		size_t (*font)(void* context, const void* element, EsThemeMenuFont font);
		// ThemeData::parseCustomShader: gives the path through appendPath and the parameters through addParameter
		void (*parseShader)(void* context, const void* element, EsText type, void* pathOut, EsAppend appendPath,
		    void* parametersOut, void (*addParameter)(void* parametersOut, EsText name, EsText value));
	};

	// Where the rules give the text results and the list entries. The callbacks must not throw.
	struct EsThemeMenuOutput
	{
		void* context;
		void (*setText)(void* context, EsThemeMenuText field, EsText value);
		void (*addIcon)(void* context, EsText name, EsText path);
		void (*addShaderParameter)(void* context, uint8_t shader, EsText name, EsText value);   // 0: fade, 1: menu
	};

	struct EsThemeMenuElementUpdate
	{
		bool setFont;
		bool setColor;
		bool setSelectedColor;
		bool setSelectorColor;
		bool setSeparatorColor;
		bool setSelectorGradientColor;
		bool setSelectorGradientType;
		bool selectorGradientType;
		size_t font;
		uint32_t color;
		uint32_t selectedColor;
		uint32_t selectorColor;
		uint32_t separatorColor;
		uint32_t selectorGradientColor;
	};

	struct EsThemeMenuBackgroundUpdate
	{
		bool setPath;
		bool setFadePath;
		bool setColor;
		bool setCenterColor;
		bool setCornerSize;
		bool setScrollbarColor;
		bool setScrollbarSize;
		bool setScrollbarCorner;
		bool setScrollbarAlignment;
		bool setFadeShader;
		bool setMenuShader;
		uint32_t color;
		uint32_t centerColor;
		uint32_t scrollbarColor;
		float scrollbarSize;
		float scrollbarCorner;
		float cornerWidth;
		float cornerHeight;
	};

	struct EsThemeMenuGroupUpdate
	{
		bool setFont;
		bool setColor;
		bool setBackgroundColor;
		bool setSeparatorColor;
		bool setLineSpacing;
		bool setVisible;
		bool setAlignment;
		bool visible;
		size_t font;
		uint32_t color;
		uint32_t backgroundColor;
		uint32_t separatorColor;
		float lineSpacing;
		int32_t alignment;
	};

	struct EsThemeMenuButtonUpdate
	{
		bool setPath;
		bool setFilledPath;
		bool setCornerSize;
		float cornerWidth;
		float cornerHeight;
	};

	struct EsThemeMenuIconsUpdate
	{
		bool setOn;
		bool setOff;
		bool setKnob;
		bool setTextInput;
		bool setTextInputActive;
		bool setOnOffAuto;
	};

	struct EsThemeMenuUpdate
	{
		EsThemeMenuBackgroundUpdate background;
		EsThemeMenuElementUpdate title;
		EsThemeMenuElementUpdate footer;
		EsThemeMenuElementUpdate text;
		EsThemeMenuElementUpdate textSmall;
		bool setGridSeparatorColor;
		uint32_t gridSeparatorColor;
		EsThemeMenuGroupUpdate group;
		EsThemeMenuButtonUpdate button;
		EsThemeMenuIconsUpdate icons;
	};

	// Loads the menu elements of the theme, including the menu icons and the automatic language
	// switch icon. `language` is EsLocale::language(). Returns the fields that changed.
	EsThemeMenuUpdate es_theme_menu_load(const EsThemeMenuHost* host, EsText language, const EsThemeMenuOutput* output);
}

#endif   // ES_RUST_THEME_MENU_H
