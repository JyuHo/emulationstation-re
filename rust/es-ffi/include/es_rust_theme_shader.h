#pragma once
#ifndef ES_RUST_THEME_SHADER_H
#define ES_RUST_THEME_SHADER_H

// Rules of the custom shaders of the themes (es-utils/src/theme_shader.rs).
// C++ gives the children and properties of a theme element and assigns the shader that they give.

#include "es_rust_text.h"

extern "C"
{
	struct EsThemeShaderProperty
	{
		EsText name;
		uint8_t type;   // ThemeElement::Property::PropertyType: 0 is String
		EsText text;    // the string of the property (Property::s)
	};

	struct EsThemeShaderChild
	{
		EsText type;
		size_t firstProperty;
		size_t propertyCount;
	};

	struct EsThemeShaderInput
	{
		const EsThemeShaderChild* children;
		size_t childCount;
		const EsThemeShaderProperty* properties;
		size_t propertyCount;
	};

	// Gives the path through appendPath and each parameter, in map order, through addParameter.
	// Returns whether there is a path (a child of this type with a non-empty one).
	bool es_theme_shader_parse(const EsThemeShaderInput* input, EsText type, void* pathOut, EsAppend appendPath,
	    void* parametersOut, void (*addParameter)(void* parametersOut, EsText name, EsText value));
}

#endif   // ES_RUST_THEME_SHADER_H
