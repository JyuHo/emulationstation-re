#pragma once
#ifndef ES_CORE_THEME_DATA_H
#define ES_CORE_THEME_DATA_H

#include "math/Vector2f.h"
#include "math/Vector4f.h"
#include "utils/FileSystemUtil.h"
#include <deque>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <sstream>
#include <vector>
#include "utils/MathExpr.h"
#include "renderers/Renderer.h"
#include "ThemeException.h"
#include "ThemeElement.h"
#include "ThemeDataElements.h"
#include "ThemeFileCache.h"

template <typename T>
class TextListComponent;

class GuiComponent;
class ImageComponent;
class NinePatchComponent;
class Sound;
class TextComponent;
class Window;
class Font;
class ThemeStoryboard;
struct EsTheme;

namespace ThemeFlags
{
	enum PropertyFlags : unsigned int
	{
		PATH = 1,
		POSITION = 2,
		SIZE = 4,
		ORIGIN = 8,
		COLOR = 16,
		FONT_PATH = 32,
		FONT_SIZE = 64,
		SOUND = 128,
		ALIGNMENT = 256,
		TEXT = 512,
		FORCE_UPPERCASE = 1024,
		LINE_SPACING = 2048,
		DELAY = 4096,
		Z_INDEX = 8192,
		ROTATION = 16384,
		VISIBLE = 32768,
		ALL = 0xFFFFFFFF
	};
}   // namespace ThemeFlags

// Parsed theme tree: a set of named views, each containing elements with typed
// properties and optional storyboards. loadFile() merges the system theme, the
// user theme and the per-game override; getElement() performs the type check
// and makeExtras() instantiates the components declared by an "extras" block.
// The menu theme (ThemeMenu) is a single shared instance with default colors.
class ThemeData
{
	friend class GuiComponent;
	friend class ThemeTree;

  public:
	class ThemeMenu
	{
	  public:
		ThemeMenu(ThemeData* theme);

		MenuBackground Background{ 0xFFFFFFFF, 0xFFFFFFFF, ":/frame.png", ":/scroll_gradient.png", Vector2f(16, 16), 0, 0.0025f, 0.01f, "innerright" };
		MenuElement Title{ 0x555555FF, 0x555555FF, 0x555555FF, 0xFFFFFFFF, 0x555555FF, true, "", nullptr };
		MenuElement Text{ 0x777777FF, 0xFFFFFFFF, 0x878787FF, 0xC6C7C6FF, 0x878787FF, true, "", nullptr };
		MenuElement TextSmall{ 0x777777FF, 0xFFFFFFFF, 0x878787FF, 0xC6C7C6FF, 0x878787FF, true, "", nullptr };
		MenuElement Footer{ 0xC6C6C6FF, 0xC6C6C6FF, 0xC6C6C6FF, 0xFFFFFFFF, 0xC6C6C6FF, true, "", nullptr };
		MenuGroupElement Group{ 0x777777FF, 0x00000010, 0xC6C7C6FF, 2.0, "", nullptr, 0 /*ALIGN_LEFT*/, false };
		IconElement Icons{ ":/on.svg", ":/off.svg", ":/auto.svg", ":/option_arrow.svg", ":/arrow.svg", ":/slider_knob.svg", ":/textinput_ninepatch.png", ":/textinput_ninepatch_active.png" };
		ButtonElement Button{ ":/button.png", ":/button_filled.png", Vector2f(16, 16) };
		GridElement Grid{ false, 0xC6C7C6FF };

		std::string getMenuIcon(const std::string name)
		{
			auto it = mMenuIcons.find(name);
			if (it != mMenuIcons.cend())
				return it->second;

			return "";
		}

	  private:
		std::map<std::string, std::string> mMenuIcons;
	};

	using ThemeElement = ::ThemeElement;

  private:
	class ThemeView
	{
	  public:
		ThemeView()
		{
			isCustomView = false;
			extraTransitionSpeed = -1.0f;
		}

		std::map<std::string, ThemeElement> elements;
		std::vector<std::string> orderedKeys;
		std::string baseType;

		std::string extraTransition;
		std::string extraTransitionDirection;
		float extraTransitionSpeed;

		std::string displayName;

		bool isCustomView;
	};

  public:
	ThemeData(bool temporary = false);

	// throws ThemeException
	// Loads one theme file and merges it over the currently parsed data. When
	// fromFile is false the XML text is taken from the theme cache instead.
	void loadFile(const std::string& system, const std::map<std::string, std::string>& sysDataMap, const std::string& path, bool fromFile = true);

	bool hasView(const std::string& view) const;
	// Null if there is no such view
	ThemeView* getView(const std::string& view) const;

	bool isCustomView(const std::string& view);
	std::string getCustomViewBaseType(const std::string& view);

	// If expectedType is an empty string, will do no type checking.
	// Returns null when the view, the element or its type does not match.
	const ThemeElement* getElement(const std::string& view, const std::string& element, const std::string& expectedType) const;
	const std::vector<std::string> getElementNames(const std::string& view, const std::string& expectedType) const;

	enum ExtraImportType : unsigned int
	{
		WITH_ACTIVATESTORYBOARD = 1,
		WITHOUT_ACTIVATESTORYBOARD = 2,
		PERGAMEEXTRAS = 4,
		ALL_EXTRAS = 1 + 2 + 4
	};

	static std::vector<GuiComponent*> makeExtras(const std::shared_ptr<ThemeData>& theme, const std::string& view, Window* window, bool forceLoad = false, ExtraImportType type = ExtraImportType::ALL_EXTRAS);

	static const std::shared_ptr<ThemeData>& getDefault();

	// Scans the theme directories and returns every theme set with its root path.
	static std::map<std::string, ThemeSet> getThemeSets();
	static std::string getThemeFromCurrentSet(const std::string& system);
	static std::string getCurrentThemeRootPath();

	bool hasSubsets()
	{
		return mSubsets.size() > 0;
	}
	static const std::shared_ptr<ThemeData::ThemeMenu>& getMenuTheme();

	std::vector<Subset> getSubSets()
	{
		return mSubsets;
	}
	// Returns the names of the subsets that apply to the given view (all when
	// the argument is empty), in theme declaration order and without duplicates.
	// The list is built from the parsed views, not from the on-disk theme.
	std::vector<std::string> getSubSetNames(const std::string ofView = "");

	std::string getDefaultSubSetValue(const std::string subsetname);

	static std::vector<Subset> getSubSet(const std::vector<Subset>& subsets, const std::string& subset);

	static void setDefaultTheme(ThemeData* theme);
	static ThemeData* getDefaultTheme()
	{
		return mDefaultTheme;
	}

	std::string getSystemThemeFolder() const;

	std::vector<std::pair<std::string, std::string>> getViewsOfTheme();
	std::string getDefaultView() const;
	std::string getDefaultTransition() const;

	// Empty if there is no such variable
	std::string getVariable(const std::string& name) const;

	std::string getViewDisplayName(const std::string& view);

	std::shared_ptr<ThemeData> clone(const std::string& viewName);
	// Merges another theme file on top of this one; perGameOverride marks the
	// values as game-specific so a later clone() can drop them again.
	bool appendFile(const std::string& path, bool perGameOverride = false);

	static bool parseCustomShader(const ThemeData::ThemeElement* elem, Renderer::ShaderInfo* pShader, const std::string& type = "shader");

  private:
	static GuiComponent* createExtraComponent(Window* window, const ThemeElement& elem, bool forceLoad = false);
	static void applySelfTheme(GuiComponent* comp, const ThemeElement& elem);

	struct CloseTheme
	{
		void operator()(EsTheme* theme) const;
	};
	std::unique_ptr<EsTheme, CloseTheme> mTheme;   // what Rust read. mViews and mSubsets are made from it
	void update();                                 // they are not right any more

	// Made when they are first needed: most systems only show two or three of the views of their theme
	mutable std::map<std::string, ThemeView> mViews;
	mutable std::mutex mViewsMutex;

	std::vector<Subset> mSubsets;

	static std::shared_ptr<ThemeData::ThemeMenu> mMenuTheme;
	static ThemeData* mDefaultTheme;
};

#endif   // ES_CORE_THEME_DATA_H
