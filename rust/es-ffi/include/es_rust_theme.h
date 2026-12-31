#pragma once
#ifndef ES_RUST_THEME_H
#define ES_RUST_THEME_H

// The part of es_rust.h for the themes.

#include "es_rust_text.h"

extern "C"
{
	// Expressions of the themes. The kind has the bits of MathExpr::ValueType: 2 for a number, 4 for a text
	struct EsValue
	{
		uint32_t kind;
		double number;
		EsText text;
	};

	// What the expressions find in C++. These functions must not throw
	struct EsExpressionHost
	{
		void* context;
		// False if there is no such variable. Null if there are no variables at all
		bool (*variable)(void* context, EsText name, EsValue* value);
		// False if there is no such function. Texts are in quotes, in the arguments and in the result
		bool (*call)(void* context, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append);
	};
	// Gives the text of the value through append. If the expression is wrong, returns false and gives the reason
	bool es_expression_evaluate(EsText text, bool asColor, const EsExpressionHost* host, EsValue* value, void* out, EsAppend append);

	// What the functions of the expressions ask of C++. These functions must not throw
	struct EsExpressionMethodHost
	{
		bool (*exists)(EsText path);
		bool (*isDirectory)(EsText path);
		uint64_t (*fileSize)(EsText path);
		void (*sizeText)(uint64_t size, bool mega, void* out, EsAppend append);
		void (*translate)(EsText text, void* out, EsAppend append);
		int64_t (*parseTime)(EsText text, EsText format);
		void (*formatTime)(int64_t time, EsText format, void* out, EsAppend append);
		void (*elapsedSince)(int64_t time, void* out, EsAppend append);
		void (*systemDateFormat)(void* out, EsAppend append);
		void (*secondsToString)(int64_t seconds, bool asTime, void* out, EsAppend append);
		void (*formatFloat)(float value, void* out, EsAppend append);
		bool clockMode12;
	};
	// False if there is no such function. Texts are in quotes, in the arguments and in the result
	bool es_expression_call_method(EsText name, const EsText* arguments, size_t count, const EsExpressionMethodHost* host, void* out, EsAppend append);

	bool es_color_is_valid(EsText text);
	bool es_color_parse(EsText text, uint32_t* color);   // 0xRRGGBBAA. False if the length of the text is wrong
	uint32_t es_color_mix(uint32_t first, uint32_t second, float percent);   // 0: the first one, 1: the second one

	// Themes. What they need of ES: these functions must not throw, and several threads can call them
	struct EsThemeHost
	{
		bool isSmallScreen;
		bool isVerticalScreen;
		bool showsHelp;
		EsText architecture;
		EsText themes;   // the folder of the user
		void (*setting)(EsText name, void* out, EsAppend append);
		bool (*exists)(EsText path);
		bool (*hasFile)(EsText path);   // also the files that are in ES
		void (*resolve)(EsText path, EsText folder, void* out, EsAppend append);
		bool (*call)(void* unused, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append);   // as in EsExpressionHost
		void (*log)(uint8_t level, EsText text);                                                                     // 0: error, 1: warning, 2: debug
	};
	enum EsThemeValueKind : uint8_t
	{
		ES_THEME_NONE,
		ES_THEME_TEXT,
		ES_THEME_COLOR,
		ES_THEME_FLOAT,
		ES_THEME_BOOL,
		ES_THEME_PAIR,
		ES_THEME_RECT
	};
	struct EsThemeValue
	{
		EsThemeValueKind kind;
		bool isTrue;
		uint32_t color;
		double number;
		float numbers[4];   // of a pair or a rect
		EsText text;
	};
	struct EsStoryboards;   // of es_rust_storyboards.h
	struct EsThemeView
	{
		EsText name;
		EsText displayName;
		EsText baseType;
		EsText extraTransition;
		EsText extraTransitionDirection;
		float extraTransitionSpeed;
		bool isCustom;
		EsTexts orderedKeys;
	};
	// Receives a view, then its elements. What comes after `open` is for this element, until its `close`
	struct EsThemeVisitor
	{
		void* context;
		void (*view)(void* context, const EsThemeView* view);
		void (*open)(void* context, EsText name, EsText type, int32_t extra);
		void (*property)(void* context, EsText name, const EsThemeValue* value);
		void (*storyboards)(void* context, EsStoryboards* storyboards);   // of the element, that has to free them
		void (*close)(void* context);
	};
	struct EsThemeVariable
	{
		EsText name;
		EsText text;
	};
	struct EsThemeVariables
	{
		const EsThemeVariable* items;
		size_t count;
	};
	struct EsThemeChoice
	{
		EsText subset;
		EsText name;
		EsText displayName;
		EsText subsetDisplayName;
		EsTexts appliesTo;
	};
	struct EsThemeInfo   // valid until the theme changes
	{
		EsText system;
		EsText defaultView;
		EsText defaultTransition;
	};
	struct EsTheme;
	EsTheme* es_theme_new(const EsThemeHost* host, EsText locale);   // null: without the settings of the user
	void es_theme_close(EsTheme* theme);
	EsTheme* es_theme_copy(const EsTheme* theme, EsText view);   // an empty name is for all the views
	// `path` is a file, or the XML itself. If it returns false, `append` receives why
	bool es_theme_load(EsTheme* theme, const EsThemeHost* host, EsText system, EsThemeVariables variables, EsText path, bool isFile, void* error, EsAppend append);
	bool es_theme_append(EsTheme* theme, const EsThemeHost* host, EsText path, bool perGameOverride);
	void es_theme_views(const EsTheme* theme, void* out, void (*add)(void* out, EsText name, EsText displayName));
	bool es_theme_visit(const EsTheme* theme, EsText view, const EsThemeVisitor* visitor);   // false if there is no such view
	void es_theme_choices(const EsTheme* theme, void* out, void (*add)(void* out, const EsThemeChoice* choice));
	EsThemeInfo es_theme_info(const EsTheme* theme);
	EsText es_theme_variable(const EsTheme* theme, EsText name);   // valid until the theme changes
	void es_theme_forget_files();                                  // they are read again by the next themes

	// What the components of the themes show: {game:name}. The objects are IBindable. These functions must not throw
	enum EsBindingKind : uint8_t
	{
		ES_BINDING_NONE,
		ES_BINDING_TEXT,   // the text goes to `append`, and so does a path
		ES_BINDING_PATH,
		ES_BINDING_INTEGER,
		ES_BINDING_NUMBER,
		ES_BINDING_BOOL,
		ES_BINDING_OBJECT
	};
	struct EsBindingProperty
	{
		EsBindingKind kind;
		bool isTrue;
		int32_t integer;
		double number;
		void* object;
	};
	struct EsBindingObjects
	{
		void (*kind)(void* object, void* out, EsAppend append);
		void* (*parent)(void* object);
		void (*property)(void* object, EsText name, EsBindingProperty* property, void* out, EsAppend append);
		void (*word)(uint8_t word, void* out, EsAppend append);   // 0: yes, 1: no, 2: unknown, 3: none
		bool (*call)(void* unused, EsText name, const EsText* arguments, size_t count, void* out, EsAppend append);
	};
	struct EsBinder
	{
		const EsBindingObjects* objects;
		void* shown;   // or null
		void* global;
		void* settings;
		bool fillsBlanks;
	};
	enum EsBoundKind : uint8_t
	{
		ES_BOUND_TEXT,
		ES_BOUND_INTEGER,
		ES_BOUND_NUMBER,
		ES_BOUND_BOOL
	};
	struct EsBound
	{
		int32_t integer;
		double number;
		bool isTrue;
	};
	EsBound es_binding_value(const EsBinder* binder, EsText property, EsBoundKind kind, EsText text, void* out, void* error, EsAppend append);
	bool es_binding_is_enabled(const EsBinder* binder, EsText text);
	bool es_binding_text(const EsBinder* binder, EsText text, void* out, EsAppend append);   // false: gives why
}

#endif   // ES_RUST_THEME_H
