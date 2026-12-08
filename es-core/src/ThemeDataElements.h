#pragma once
#ifndef ES_CORE_THEME_DATA_ELEMENTS_H
#define ES_CORE_THEME_DATA_ELEMENTS_H

#include "math/Vector2f.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"

#include <memory>
#include <string>
#include <vector>

class Font;

// Data-only theme descriptors shared by ThemeData and the menu/theme parsers.
// They intentionally carry no parsing code so ThemeData.h stays focused on the
// public interface.
struct ThemeSet
{
	std::string path;

	inline std::string getName() const
	{
		return Utils::FileSystem::getStem(path);
	}
	inline std::string getThemePath(const std::string& system) const
	{
		return path + "/" + system + "/theme.xml";
	}
};

struct Subset
{
	Subset(const std::string& set, const std::string& nm, const std::string& dn, const std::string& ssdn)
	{
		subset = set;
		name = nm;
		displayName = dn;
		subSetDisplayName = ssdn;
	}

	std::string subset;
	std::string name;

	std::string displayName;

	std::vector<std::string> appliesTo;

	std::string subSetDisplayName;
};

struct GridElement
{
	bool hasSeparatorColor;
	unsigned int separatorColor;
};

struct MenuElement
{
	unsigned int color;
	unsigned int selectedColor;
	unsigned int selectorColor;
	unsigned int separatorColor;
	unsigned int selectorGradientColor;
	bool selectorGradientType;
	std::string path;
	std::shared_ptr<Font> font;
};

struct MenuBackground
{
	unsigned int color;
	unsigned int centerColor;
	std::string path;
	std::string fadePath;
	Vector2f cornerSize;

	unsigned int scrollbarColor;
	float scrollbarSize;
	float scrollbarCorner;
	std::string scrollbarAlignment;

	Renderer::ShaderInfo shader;
	Renderer::ShaderInfo menuShader;
};

struct MenuGroupElement
{
	unsigned int color;
	unsigned int backgroundColor;
	unsigned int separatorColor;
	float lineSpacing;
	std::string path;
	std::shared_ptr<Font> font;
	int alignment;
	bool visible;
};

struct IconElement
{
	std::string on;
	std::string off;
	std::string onoffauto;
	std::string option_arrow;
	std::string arrow;
	std::string knob;
	std::string textinput_ninepatch;
	std::string textinput_ninepatch_active;
};

struct ButtonElement
{
	std::string path;
	std::string filledPath;
	Vector2f cornerSize;
};

#endif   // ES_CORE_THEME_DATA_ELEMENTS_H
