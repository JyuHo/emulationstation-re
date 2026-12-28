// The C++ code that es-utils/src/theme.rs replaced.
#pragma once
#ifndef ES_RUST_TESTS_OLD_THEME_DATA_H
#define ES_RUST_TESTS_OLD_THEME_DATA_H

#include "OldShaders.h"
#include "OldStoryboard.h"
#include "ThemeData.h"
#include "utils/XmlNode.h"

#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// ThemeElement, when its storyboards were in C++
class OldThemeElement
{
  public:
	using Property = ThemeElement::Property;

	OldThemeElement() = default;
	OldThemeElement(const OldThemeElement& src)
	    : extra(src.extra), type(src.type), children(src.children), properties(src.properties)
	{
		for (const auto& sb : src.mStoryBoards)
			mStoryBoards[sb.first] = new ThemeStoryboard(*sb.second);
	}
	~OldThemeElement()
	{
		for (const auto& sb : mStoryBoards)
			delete sb.second;
	}

	int extra = 0;
	std::string type;
	std::map<std::string, ThemeStoryboard*> mStoryBoards;
	std::vector<std::pair<std::string, OldThemeElement>> children;
	std::unordered_map<std::string, Property> properties;
};

// Vector4f::parseString
inline Vector4f parseVector4f(const std::string& text)
{
	const OldShaders::Numbers numbers = OldShaders::parseString(text);
	return Vector4f(numbers[0], numbers[1], numbers[2], numbers[3]);
}

class OldThemeVariables : public std::map<std::string, std::string, std::less<>>
{
  public:
	std::string resolvePlaceholders(const std::string& text) const;
};

// The message is made while the theme is read
class OldThemeException : public std::exception
{
  public:
	std::string msg;

	void setFiles(const std::deque<std::string>& files);
};

template <typename T>
OldThemeException& operator<<(OldThemeException& e, T appendMsg)
{
	std::stringstream ss;
	ss << e.msg << appendMsg;
	e.msg = ss.str();
	return e;
}

class OldThemeData
{
  public:
	using ThemeElement = OldThemeElement;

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

		std::string displayName;

		bool isCustomView;
	};

	OldThemeData(bool temporary = false);

	void loadFile(const std::string& system, const std::map<std::string, std::string>& sysDataMap, const std::string& path, bool fromFile = true);
	std::shared_ptr<OldThemeData> clone(const std::string& viewName);
	bool appendFile(const std::string& path, bool perGameOverride = false);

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

	std::string resolveSystemVariable(const std::string& systemThemeFolder, const std::string& path);
	std::string resolvePlaceholders(const std::string& text);

	std::string getVariable(const std::string& name) const
	{
		auto it = mVariables.find(name);
		return it != mVariables.cend() ? it->second : "";
	}

	std::string mColorset;
	std::string mIconset;
	std::string mMenu;
	std::string mSystemview;
	std::string mGamelistview;
	std::string mSystemThemeFolder;
	std::string mLanguage;
	std::string mLangAndRegion;
	std::string mRegion;

	OldThemeVariables mVariables;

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
	bool mPerGameOverrideTmp;
	Utils::MathExpr::ValueMap mEvaluatorVariables;
};

bool readOldStoryboard(ThemeStoryboard& storyboard, const Utils::Xml::Node& root, const std::map<std::string, OldThemeData::ElementPropertyType>& typeMap, const std::string& relativePath, const OldThemeVariables& variables);

#endif   // ES_RUST_TESTS_OLD_THEME_DATA_H
