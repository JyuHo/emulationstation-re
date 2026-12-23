#pragma once
#ifndef ES_CORE_THEME_DATA_H
#define ES_CORE_THEME_DATA_H

#include "math/Vector2f.h"
#include "math/Vector4f.h"
#include "utils/FileSystemUtil.h"
#include <deque>
#include <map>
#include <set>
#include <unordered_map>
#include <memory>
#include <mutex>
#include <sstream>
#include <vector>
#include "utils/MathExpr.h"
#include "utils/XmlNode.h"
#include "renderers/Renderer.h"
#include "ThemeVariables.h"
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

		std::vector<std::string> baseTypes;

		bool isOfType(const std::string type);

		std::string displayName;

		bool isCustomView;
	};

  public:
	ThemeData(bool temporary = false);

	// throws ThemeException
	// Loads one theme file and merges it over the currently parsed data. When
	// fromFile is false the XML text is taken from the theme cache instead.
	void loadFile(const std::string& system, const std::map<std::string, std::string>& sysDataMap, const std::string& path, bool fromFile = true);

	enum ElementPropertyType
	{
		NORMALIZED_RECT,
		NORMALIZED_PAIR,
		PATH,
		STRING,
		COLOR,
		FLOAT,
		BOOLEAN
	};

	bool hasView(const std::string& view);
	ThemeView* getView(const std::string& view);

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

	std::string getSystemThemeFolder()
	{
		return mSystemThemeFolder;
	}

	std::vector<std::pair<std::string, std::string>> getViewsOfTheme();
	std::string getDefaultView()
	{
		return mDefaultView;
	};
	std::string getDefaultTransition()
	{
		return mDefaultTransition;
	};

	std::string getVariable(std::string name)
	{
		if (mVariables.find(name) != mVariables.cend())
			return mVariables[name];

		return "";
	}

	std::string getViewDisplayName(const std::string& view);

	std::shared_ptr<ThemeData> clone(const std::string& viewName);
	// Merges another theme file on top of this one; perGameOverride marks the
	// values as game-specific so a later clone() can drop them again.
	bool appendFile(const std::string& path, bool perGameOverride = false);

	static bool parseCustomShader(const ThemeData::ThemeElement* elem, Renderer::ShaderInfo* pShader, const std::string& type = "shader");

  private:
	static std::map<std::string, std::map<std::string, ElementPropertyType>> sElementMap;
	static std::set<std::string> sSupportedItemTemplate;
	static std::set<std::string> sSupportedFeatures;
	static std::set<std::string> sSupportedViews;
	static std::map<std::string, std::string> sBaseClasses;

	std::deque<std::string> mPaths;
	float mVersion;

	std::string mDefaultView;
	std::string mDefaultTransition;

	void parseTheme(const Utils::Xml::Node& root);

	void parseFeature(const Utils::Xml::Node& node);
	void parseInclude(const Utils::Xml::Node& node);
	void parseVariable(const Utils::Xml::Node& node);
	void parseVariables(const Utils::Xml::Node& root);
	void parseViews(const Utils::Xml::Node& themeRoot);
	void parseCustomView(const Utils::Xml::Node& node, const Utils::Xml::Node& root);
	void parseViewElement(const Utils::Xml::Node& node);
	void parseView(const Utils::Xml::Node& viewNode, ThemeView& view, bool overwriteElements = true);
	void parseElement(const Utils::Xml::Node& elementNode, const std::map<std::string, ElementPropertyType>& typeMap, ThemeElement& element, ThemeView& view, bool overwrite = true);
	bool parseRegion(const Utils::Xml::Node& node);
	bool parseSubset(const Utils::Xml::Node& node);
	bool isFirstSubset(const Utils::Xml::Node& node);
	bool parseLanguage(const Utils::Xml::Node& node);
	bool parseFilterAttributes(const Utils::Xml::Node& node);
	void parseSubsetElement(const Utils::Xml::Node& root);
	void parseSubsetsDefaults(const Utils::Xml::Node& root);

	void processElement(const Utils::Xml::Node& root, ThemeElement& element, const std::string& name, const std::string& value, ElementPropertyType type);

	void parseCustomViewBaseClass(const Utils::Xml::Node& root, ThemeView& view, const std::string& baseClass);
	bool findPropertyFromBaseClass(const std::string& typeName, const std::string& propertyName, ElementPropertyType& type);

	static GuiComponent* createExtraComponent(Window* window, const ThemeElement& elem, bool forceLoad = false);
	static void applySelfTheme(GuiComponent* comp, const ThemeElement& elem);

	std::string resolveSystemVariable(const std::string& systemThemeFolder, const std::string& path);
	std::string resolvePlaceholders(const std::string& text);

	std::string mColorset;
	std::string mIconset;
	std::string mMenu;
	std::string mSystemview;
	std::string mGamelistview;
	std::string mSystemThemeFolder;
	std::string mLanguage;
	std::string mLangAndRegion;
	std::string mRegion;

	ThemeVariables mVariables;

	template <typename Key, typename Value>
	class UnsortedViewMap   //: public std::vector<std::pair<std::string, ThemeView>>
	{
	  private:
		std::vector<std::pair<Key, Value>> items;
		std::unordered_map<Key, size_t> index_map;

	  public:
		UnsortedViewMap() = default;
		UnsortedViewMap(std::initializer_list<std::pair<Key, Value>> initList)
		{
			items.reserve(initList.size());
			for (const auto& pair : initList)
				insert(pair.first, pair.second);
		}

		void clear()
		{
			items.clear();
			index_map.clear();
		}

		size_t size() const
		{
			return items.size();
		}
		bool empty() const
		{
			return items.empty();
		}

		std::pair<typename std::vector<std::pair<Key, Value>>::iterator, bool> insert(const std::pair<Key, Value>& pair)
		{
			return insert(pair.first, pair.second);
		}

		std::pair<typename std::vector<std::pair<Key, Value>>::iterator, bool> insert(const Key& key, const Value& value)
		{
			auto it = index_map.find(key);
			if (it != index_map.end())
				return { items.begin() + it->second, false };

			index_map[key] = items.size();
			items.emplace_back(key, value);
			return { items.end() - 1, true };
		}

		auto begin()
		{
			return items.begin();
		}
		auto end()
		{
			return items.end();
		}
		auto begin() const
		{
			return items.cbegin();
		}
		auto end() const
		{
			return items.cend();
		}
		auto cbegin() const
		{
			return items.cbegin();
		}
		auto cend() const
		{
			return items.cend();
		}

		typename std::vector<std::pair<Key, Value>>::iterator find(const Key& key)
		{
			auto it = index_map.find(key);
			if (it == index_map.end())
				return items.end();

			return items.begin() + it->second;
		}

		typename std::vector<std::pair<Key, Value>>::const_iterator find(const Key& key) const
		{
			auto it = index_map.find(key);
			if (it == index_map.end())
				return items.end();

			return items.begin() + it->second;
		}

		void erase(const Key& key)
		{
			auto it = index_map.find(key);
			if (it == index_map.end())
				return;

			size_t idx = it->second;

			if (idx != items.size() - 1)
			{
				std::swap(items[idx], items.back());
				index_map[items[idx].first] = idx;
			}

			items.pop_back();
			index_map.erase(it);
		}
	};

	UnsortedViewMap<std::string, ThemeView> mViews;

	std::vector<Subset> mSubsets;
	std::map<std::string, std::string> mSubsetDefault;

	static std::shared_ptr<ThemeData::ThemeMenu> mMenuTheme;
	static ThemeData* mDefaultTheme;

	bool mPerGameOverrideTmp;

	Utils::MathExpr::ValueMap mEvaluatorVariables;
};

#endif   // ES_CORE_THEME_DATA_H
