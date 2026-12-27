#pragma once
#ifndef ES_CORE_THEME_TREE_H
#define ES_CORE_THEME_TREE_H

#include "ThemeData.h"
#include "es_rust_theme.h"

#include <string>
#include <utility>
#include <vector>

// Makes what the components use from the theme that Rust read
class ThemeTree
{
  public:
	using ThemeView = ThemeData::ThemeView;

	// False if there is no such view
	static bool readView(const EsTheme* theme, const std::string& name, ThemeView& view);
	// The names, and the ones to show
	static std::vector<std::pair<std::string, std::string>> readViewNames(const EsTheme* theme);
	static std::vector<Subset> readSubsets(const EsTheme* theme);

  private:
	explicit ThemeTree(ThemeView& view)
	    : mView(view) {}

	static void setView(void* tree, const EsThemeView* view) noexcept;
	static void openElement(void* tree, EsText name, EsText type, int32_t extra) noexcept;
	static void addProperty(void* tree, EsText name, const EsThemeValue* value) noexcept;
	static void addStoryboard(void* tree, const EsThemeStoryboard* storyboard) noexcept;
	static void closeElement(void* tree) noexcept;

	ThemeView& mView;
	std::vector<ThemeElement*> mElements;   // the one that is open, after the ones that contain it
};

#endif   // ES_CORE_THEME_TREE_H
