// The C++ code that es-utils/src/theme.rs replaced.
#include "OldThemeData.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "anim/ThemeStoryboard.h"
#include "renderers/Renderer.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/HtmlColor.h"
#include "utils/Platform.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <unordered_set>

bool OldThemeData::isFirstSubset(const Utils::Xml::Node& node)
{
	const std::string subsetToFind = resolvePlaceholders(node.attribute("subset"));
	const std::string name = node.attribute("name");

	for (const auto& it : mSubsets)
		if (it.subset == subsetToFind)
			return it.name == name;

	return false;
}

// An include with a subset is only read when the user chose it. $system in its path that leads to no file is
// replaced by "default"
void OldThemeData::parseInclude(const Utils::Xml::Node& node)
{
	if (!parseFilterAttributes(node))
		return;

	if (!parseSubset(node))
		return;

	std::string relPath = resolvePlaceholders(node.text());
	if (relPath.empty())
		return;

	std::string path = Utils::FileSystem::resolveRelativePath(resolveSystemVariable(mSystemThemeFolder, relPath), Utils::FileSystem::getParent(mPaths.back()), true);

	if (!ResourceManager::getInstance()->fileExists(path))
	{
		if (relPath.find('$') != std::string::npos && relPath.find("${") == std::string::npos)
		{
			path = Utils::FileSystem::resolveRelativePath(resolveSystemVariable("default", relPath), Utils::FileSystem::getParent(mPaths.back()), true);
			if (ResourceManager::getInstance()->fileExists(path))
			{
				if (mPaths.size() == 1)
					mSystemThemeFolder = "default";
			}
			else
			{
				LOG(LogWarning) << "Included file \"" << relPath << "\" not found! (resolved to \"" << path << "\")";
				return;
			}
		}
		else
		{
			LOG(LogWarning) << "Included file \"" << relPath << "\" not found! (resolved to \"" << path << "\")";
			return;
		}
	}

	appendFile(path);
}

// Some themes put views in features: they are read only if ES has this feature, and the system a manufacturer
void OldThemeData::parseFeature(const Utils::Xml::Node& node)
{
	if (!node.hasAttribute("supported"))
	{
		LOG(LogWarning) << "Feature missing \"supported\" attribute!";
		return;
	}

	if (!parseFilterAttributes(node))
		return;

	const std::string supportedAttr = node.attribute("supported");

	if (supportedAttr == "manufacturer")
	{
		auto it = mVariables.find("system.manufacturer");
		if (it == mVariables.cend() || (*it).second.empty())
			return;
	}

	if (sSupportedFeatures.find(supportedAttr) != sSupportedFeatures.cend())
		parseViews(node);
}

// A value with an operator or another variable is computed: what cannot be is kept as a text
void OldThemeData::parseVariable(const Utils::Xml::Node& node)
{
	std::string key = node.name();
	if (key.empty())
		return;

	if (!parseFilterAttributes(node))
		return;

	std::string val = node.text();

	if (key == "variable" && node.hasAttribute("name") && node.hasAttribute("value"))
	{
		key = node.attribute("name");
		val = resolvePlaceholders(node.attribute("value"));
	}

	if (val == "true" || val == "false")
	{
		mVariables[key] = val;
		mEvaluatorVariables[key] = val == "true" ? 1 : 0;
	}
	else if (val.find("${") != std::string::npos || val.find('=') != std::string::npos || val.find('>') != std::string::npos || val.find('<') != std::string::npos)
	{
		try
		{
			auto ret = Utils::MathExpr::evaluate(val.c_str(), &mEvaluatorVariables);
			mEvaluatorVariables[key] = ret;

			if (ret.isString())
				mVariables[key] = ret.toString();
			else
				mVariables[key] = std::to_string(ret.toNumber());
		}
		catch (std::domain_error& e)
		{
			val = resolvePlaceholders(val);

			mVariables[key] = val;
			mEvaluatorVariables[key] = val;
		}
	}
	else
	{
		val = resolvePlaceholders(val);

		mVariables[key] = val;
		mEvaluatorVariables[key] = val;
	}
}

void OldThemeData::parseVariables(const Utils::Xml::Node& root)
{
	for (const auto& variables : root.children("variables"))
	{
		if (!parseFilterAttributes(variables))
			continue;

		for (Utils::Xml::Node node = variables.firstChild(); node; node = node.next())
			parseVariable(node);
	}
}

// The first include that suits this screen, language... is the default choice of a subset
void OldThemeData::parseSubsetsDefaults(const Utils::Xml::Node& root)
{
	for (const auto& node : root.children("subset"))
	{
		const std::string name = node.attribute("name");
		if (name.empty())
			continue;

		if (!parseFilterAttributes(node))
		{
			if (mSubsetDefault.find(name) == mSubsetDefault.cend())
				mSubsetDefault[name] = "undefined";

			continue;
		}

		for (const auto& child : node.children("include"))
		{
			if (!parseFilterAttributes(child))
				continue;

			const std::string defaultValue = child.attribute("name");
			if (!defaultValue.empty())
			{
				mSubsetDefault[name] = defaultValue;
				break;
			}
		}
	}
}

// A <subset> is a list of includes, one for each choice: each gets the name of the subset, as the older themes write it
void OldThemeData::parseSubsetElement(const Utils::Xml::Node& root)
{
	if (!parseFilterAttributes(root))
		return;

	const std::string name = root.attribute("name");
	const std::string displayName = resolvePlaceholders(root.attribute("displayName"));
	const std::string appliesTo = root.attribute("appliesTo");

	for (const auto& source : root.children("include"))
	{
		// the DOM is shared by the systems (ThemeFileCache): change a copy of the include
		Utils::Xml::Document includeDocument;
		Utils::Xml::Node node = includeDocument.root().appendCopy(source);

		node.setAttribute("subset", name);

		if (!appliesTo.empty())
		{
			node.setAttribute("appliesTo", appliesTo);
		}

		if (!displayName.empty())
		{
			node.setAttribute("subSetDisplayName", displayName);
		}

		parseInclude(node);
	}
}

// Whether the element is for the language of the user: "fr", or "fr_ca" with its region, in a list with commas
bool OldThemeData::parseLanguage(const Utils::Xml::Node& node)
{
	if (!node.hasAttribute("lang"))
		return true;

	const std::string nameAttr = Utils::String::toLower(node.attribute("lang"));
	if (nameAttr.empty() || nameAttr == "default")
		return true;

	const char* delim = " \t\r\n,";

	size_t prevOff = nameAttr.find_first_not_of(delim, 0);
	size_t off = nameAttr.find_first_of(delim, prevOff);
	while (off != std::string::npos || prevOff != std::string::npos)
	{
		std::string elemKey = nameAttr.substr(prevOff, off - prevOff);
		prevOff = nameAttr.find_first_not_of(delim, off);
		off = nameAttr.find_first_of(delim, prevOff);
		if (elemKey == mLanguage || elemKey == mLangAndRegion)
			return true;
	}

	return false;
}

// Whether the element is for the region that the user chose. Every region of the theme becomes a choice in the menu
bool OldThemeData::parseRegion(const Utils::Xml::Node& node)
{
	if (!node.hasAttribute("region"))
		return true;

	const std::string nameAttr = Utils::String::toLower(node.attribute("region"));
	if (nameAttr.empty() || nameAttr == "default")
		return true;

	bool add = true;

	for (const auto& sb : mSubsets)
	{
		if (sb.subset == "region" && sb.name == nameAttr)
		{
			add = false;
			break;
		}
	}

	if (add)
		mSubsets.emplace_back("region", nameAttr, nameAttr, "region");

	const char* delim = " \t\r\n,";

	size_t prevOff = nameAttr.find_first_not_of(delim, 0);
	size_t off = nameAttr.find_first_of(delim, prevOff);
	while (off != std::string::npos || prevOff != std::string::npos)
	{
		std::string elemKey = nameAttr.substr(prevOff, off - prevOff);
		prevOff = nameAttr.find_first_not_of(delim, off);
		off = nameAttr.find_first_of(delim, prevOff);
		if (elemKey == mRegion)
			return true;
	}

	return false;
}

// Parses a subset declaration and its element overrides. Subsets are applied
// on top of the base view, so missing attributes keep the parent value.
bool OldThemeData::parseSubset(const Utils::Xml::Node& node)
{
	if (!node.hasAttribute("subset"))
		return true;

	const std::string subsetAttr = resolvePlaceholders(node.attribute("subset"));
	const std::string nameAttr = resolvePlaceholders(node.attribute("name"));

	if (!subsetAttr.empty())
	{
		std::string displayNameAttr = resolvePlaceholders(node.attribute("displayName"));
		if (displayNameAttr.empty())
			displayNameAttr = nameAttr;

		std::string subSetDisplayNameAttr = resolvePlaceholders(node.attribute("subSetDisplayName"));
		if (subSetDisplayNameAttr.empty())
		{
			std::string byVarName = getVariable("subset." + subsetAttr);
			if (!byVarName.empty())
				subSetDisplayNameAttr = byVarName;
		}

		bool add = true;

		for (const Subset& sb : mSubsets)
		{
			if (sb.subset == subsetAttr && sb.name == nameAttr)
			{
				add = false;
				break;
			}
		}

		if (add)
		{
			/*
			Subset subSet(subsetAttr, nameAttr, displayNameAttr, subSetDisplayNameAttr);

			std::string appliesToAttr = resolvePlaceholders(node.attribute("appliesTo"));
			if (!appliesToAttr.empty())
			    subSet.appliesTo = Utils::String::splitAny(appliesToAttr, ", ", true);
			    */
			mSubsets.emplace_back(subsetAttr, nameAttr, displayNameAttr, subSetDisplayNameAttr);

			std::string appliesToAttr = resolvePlaceholders(node.attribute("appliesTo"));
			if (!appliesToAttr.empty())
				mSubsets.back().appliesTo = Utils::String::splitAny(appliesToAttr, ", ", true);

			//		mSubsets.push_back(subSet);
		}
	}

	if (subsetAttr == "colorset")
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + ".colorset");
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else if (nameAttr == mColorset || (mColorset.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "iconset")
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + ".iconset");
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else if (nameAttr == mIconset || (mIconset.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "menu")
	{
		if (nameAttr == mMenu || (mMenu.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "systemview")
	{
		if (nameAttr == mSystemview || (mSystemview.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else if (subsetAttr == "gamelistview")
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + ".gamelistview");
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else if (nameAttr == mGamelistview || (mGamelistview.empty() && isFirstSubset(node)))
		{
			mVariables["subset." + subsetAttr] = nameAttr;
			mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
			return true;
		}
	}
	else
	{
		std::string perSystemSetName = Settings::getInstance()->getString("subset." + mSystemThemeFolder + "." + subsetAttr);
		if (!perSystemSetName.empty())
		{
			if (nameAttr == perSystemSetName)
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
		else
		{
			std::string setID = Settings::getInstance()->getString("subset." + subsetAttr);
			if (nameAttr == setID || (setID.empty() && isFirstSubset(node)))
			{
				mVariables["subset." + subsetAttr] = nameAttr;
				mEvaluatorVariables["subset." + subsetAttr] = nameAttr;
				return true;
			}
		}
	}

	return false;
}

// Since the version 7 of the format, a theme is read in the order of its file. The older themes were written for
// front-ends that read the includes first, then the views, and the features at the end
void OldThemeData::parseTheme(const Utils::Xml::Node& root)
{
	if (root.hasAttribute("defaultView"))
		mDefaultView = root.attribute("defaultView");

	if (root.hasAttribute("defaultTransition"))
		mDefaultTransition = root.attribute("defaultTransition");

	if (mVersion <= 6)
	{
		// Unfortunately, recalbox does not do things in order, features have to be loaded after
		for (const auto& node : root.children("include"))
			parseInclude(node);

		for (const auto& node : root.children("view"))
			parseViewElement(node);

		for (const auto& node : root.children("customView"))
			parseCustomView(node, root);

		// Unfortunately, recalbox & retropie don't process elements in order, features have to be loaded last
		for (const auto& node : root.children("feature"))
			parseFeature(node);
	}
	else
	{
		parseSubsetsDefaults(root);

		for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
		{
			if (!parseFilterAttributes(node))
				continue;

			std::string name = node.name();

			if (name == "include")
				parseInclude(node);
			else if (name == "view")
				parseViewElement(node);
			else if (name == "customView")
				parseCustomView(node, root);
			else if (name == "subset")
				parseSubsetElement(node);
			else if (name == "feature")
				parseFeature(node);
		}
	}
}

void OldThemeData::parseViews(const Utils::Xml::Node& root)
{
	for (const auto& node : root.children("view"))
		parseViewElement(node);
}

// The name of an element can be a list, "logo, background": each one gets the same properties
void OldThemeData::parseView(const Utils::Xml::Node& root, ThemeView& view, bool overwriteElements)
{
	if (!parseFilterAttributes(root))
		return;

	if (root.hasAttribute("extraTransition"))
		view.extraTransition = root.attribute("extraTransition");

	if (root.hasAttribute("extraTransitionSpeed"))
		view.extraTransitionSpeed = Utils::String::toFloat(root.attribute("extraTransitionSpeed"));

	if (root.hasAttribute("extraTransitionDirection"))
		view.extraTransitionDirection = root.attribute("extraTransitionDirection");

	for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
	{
		if (!node.hasAttribute("name"))
		{
			LOG(LogWarning) << "Element of type \"" << node.name() << "\" missing \"name\" attribute!";
			continue;
		}

		auto elemTypeIt = sElementMap.find(node.name());
		if (elemTypeIt == sElementMap.cend())
		{
			LOG(LogWarning) << "Unknown element of type \"" << node.name() << "\"!";
			continue;
		}

		if (!parseFilterAttributes(node))
			continue;

		const char* delim = " \t\r\n,";
		const std::string nameAttr = node.attribute("name");
		size_t prevOff = nameAttr.find_first_not_of(delim, 0);
		size_t off = nameAttr.find_first_of(delim, prevOff);
		while (off != std::string::npos || prevOff != std::string::npos)
		{
			std::string elemKey = nameAttr.substr(prevOff, off - prevOff);
			prevOff = nameAttr.find_first_not_of(delim, off);
			off = nameAttr.find_first_of(delim, prevOff);

			parseElement(node, elemTypeIt->second,
			    view.elements.insert(std::pair<std::string, ThemeElement>(elemKey, ThemeElement())).first->second, view, overwriteElements);

			if (std::find(view.orderedKeys.cbegin(), view.orderedKeys.cend(), elemKey) == view.orderedKeys.cend())
				view.orderedKeys.push_back(elemKey);
		}
	}
}

// Filter attribute parsing.
//
// Parses view/element filters (system, genre, players, language, region,
// favorites and custom filters) and rejects malformed values instead of
// silently accepting them.



void OldThemeData::parseViewElement(const Utils::Xml::Node& node)
{
	if (!node.hasAttribute("name"))
	{
		LOG(LogWarning) << "View missing \"name\" attribute!";
		return;
	}

	const char* delim = " \t\r\n,";
	const std::string nameAttr = node.attribute("name");
	size_t prevOff = nameAttr.find_first_not_of(delim, 0);
	size_t off = nameAttr.find_first_of(delim, prevOff);
	std::string viewKey;
	while (off != std::string::npos || prevOff != std::string::npos)
	{
		viewKey = nameAttr.substr(prevOff, off - prevOff);
		prevOff = nameAttr.find_first_not_of(delim, off);
		off = nameAttr.find_first_of(delim, prevOff);

		if (sSupportedViews.find(viewKey) != sSupportedViews.cend())
		{
			ThemeView& view = mViews.insert(viewKey, ThemeView()).first->second;
			parseView(node, view);

			for (auto it = mViews.cbegin(); it != mViews.cend(); ++it)
			{
				if (it->second.isCustomView && it->second.baseType == viewKey)
				{
					ThemeView& customView = (ThemeView&)it->second;
					parseView(node, customView);
				}
			}
		}
	}
}

// Unknown filter names are ignored for forward compatibility, while invalid
// values (for example a non-numeric player count) are logged and skipped. The
// filters are stored as normalized strings so comparisons stay deterministic.
// Multiple values for the same filter are merged, and the special "all" value
// clears the filter instead of being stored.
bool OldThemeData::parseFilterAttributes(const Utils::Xml::Node& node)
{
	if (!parseRegion(node))
		return false;

	if (!parseLanguage(node))
		return false;

	if (node.hasAttribute("if"))
	{
		std::string ifAttribute = node.attribute("if");
		if (!ifAttribute.empty())
		{
			try
			{
				float evaluationResult = Utils::MathExpr::evaluate(ifAttribute.c_str(), &mEvaluatorVariables).toNumber();
				if (evaluationResult == 0)
					return false;
			}
			catch (std::domain_error& e)
			{
				LOG(LogError) << "if \"" << ifAttribute << "\" expression is invalid : " << e.what();
				return false;
			}
		}
	}

	if (node.hasAttribute("tinyScreen"))
	{
		const std::string tinyScreenAttr = node.attribute("tinyScreen");

		if (!Renderer::isSmallScreen() && tinyScreenAttr == "true")
			return false;
		else if (Renderer::isSmallScreen() && tinyScreenAttr == "false")
			return false;
	}

	if (node.hasAttribute("verticalScreen"))
	{
		const std::string tinyScreenAttr = node.attribute("verticalScreen");

		bool verticalScreen = Renderer::getScreenHeight() > Renderer::getScreenWidth();

		if (!verticalScreen && tinyScreenAttr == "true")
			return false;
		else if (verticalScreen && tinyScreenAttr == "false")
			return false;
	}

	if (node.hasAttribute("ifHelpPrompts"))
	{
		const std::string helpVisibleAttr = node.attribute("ifHelpPrompts");
		bool help = Settings::getInstance()->getBool("ShowHelpPrompts");

		if (!help && helpVisibleAttr == "true")
			return false;
		else if (help && helpVisibleAttr == "false")
			return false;
	}

	if (node.hasAttribute("ifCheevos"))
	{
		const std::string hasCheevosAttr = node.attribute("ifCheevos");

		auto cheevos = mVariables.find("system.cheevos");
		bool hasCheevos = cheevos != mVariables.cend() && cheevos->second == "true";

		if (!hasCheevos && hasCheevosAttr == "true")
			return false;
		else if (hasCheevos && hasCheevosAttr == "false")
			return false;
	}

	if (node.hasAttribute("ifArch"))
	{
		std::string arch = Utils::Platform::getArchString();
		if (!arch.empty())
		{
			const std::string ifBoard = Utils::String::toLower(node.attribute("ifArch"));

			bool hasValue = false;
			auto values = Utils::String::splitAny(Utils::String::trim(ifBoard), ",|", true);
			for (const auto& value : values)
				if (arch == value)
					hasValue = true;

			if (!hasValue)
				return false;
		}
	}

	if (node.hasAttribute("ifNotArch"))
	{
		std::string arch = Utils::Platform::getArchString();
		if (!arch.empty())
		{
			const std::string ifBoard = Utils::String::toLower(node.attribute("ifNotArch"));

			auto values = Utils::String::splitAny(Utils::String::trim(ifBoard), "|,", true);
			for (const auto& value : values)
				if (arch == value)
					return false;
		}
	}

	if (node.hasAttribute("ifSubset"))
	{
		const std::string ifSubset = node.attribute("ifSubset");
		for (const auto& subset : Utils::String::split(ifSubset, ',', true))
		{
			auto splits = Utils::String::split(Utils::String::trim(subset), ':', true);
			if (splits.size() == 2)
			{
				const std::string subsetToFind = Utils::String::trim(splits[0]);
				const std::string subsetValue = Utils::String::trim(splits[1]);

				std::string selectedSubset = Settings::getInstance()->getString("subset." + mSystemThemeFolder + "." + subsetToFind);
				if (selectedSubset.empty())
				{
					selectedSubset = Settings::getInstance()->getString("subset." + subsetToFind);

					if (subsetToFind == "systemview")
						selectedSubset = mSystemview;
					else if (subsetToFind == "gamelistview")
						selectedSubset = mGamelistview;
					else if (subsetToFind == "iconset")
						selectedSubset = mIconset;
					else if (subsetToFind == "colorset")
						selectedSubset = mColorset;
				}

				if (selectedSubset.empty())
				{
					auto it = mSubsetDefault.find(subsetToFind);
					if (it != mSubsetDefault.cend())
						selectedSubset = it->second;
				}

				if (selectedSubset.empty())
					return true;

				bool hasValue = false;

				auto values = Utils::String::split(Utils::String::trim(subsetValue), '|', true);
				for (const auto& value : values)
					if (selectedSubset == value)
						hasValue = true;

				if (!hasValue)
					return false;
			}
		}
	}

	return true;
}

void OldThemeData::parseCustomViewBaseClass(const Utils::Xml::Node& root, ThemeView& view, const std::string& baseClass)
{
	auto baseviewit = mViews.find(baseClass);
	if (baseviewit == mViews.cend())
		return;

	// Avoid recursion
	if (std::find(view.baseTypes.cbegin(), view.baseTypes.cend(), baseClass) != view.baseTypes.cend())
		return;

	view.baseType = baseClass;
	view.baseTypes.push_back(baseClass);

	ThemeView& baseView = baseviewit->second;
	if (!baseView.baseType.empty())
		parseCustomViewBaseClass(root, view, baseView.baseType);

	// a view made from itself used to read elements that it had removed
	if (&baseView == &view)
		return;

	std::unordered_set<std::string> existingKeys(view.orderedKeys.begin(), view.orderedKeys.end());

	for (auto& element : baseView.elements)
	{
		view.elements.erase(element.first);
		view.elements.insert(std::pair<std::string, ThemeElement>(element.first, element.second));

		if (existingKeys.find(element.first) == existingKeys.cend())
		{
			view.orderedKeys.push_back(element.first);
			existingKeys.insert(element.first);
		}
	}
}

void OldThemeData::parseCustomView(const Utils::Xml::Node& node, const Utils::Xml::Node& root)
{
	if (!node.hasAttribute("name"))
		return;

	if (!parseFilterAttributes(node))
		return;

	std::string viewKey = node.attribute("name");
	std::string inherits = node.attribute("inherits");

	if (viewKey.find(',') != std::string::npos && inherits.empty())
	{
		for (const auto& name : Utils::String::split(viewKey, ','))
		{
			std::string trim = Utils::String::trim(name);
			if (mViews.find(trim) != mViews.cend())
			{
				ThemeView& view = mViews.insert(trim, ThemeView()).first->second;

				if (node.hasAttribute("displayName"))
					view.displayName = resolvePlaceholders(node.attribute("displayName"));

				parseView(node, view);
			}
		}

		return;
	}

	ThemeView& view = mViews.insert(viewKey, ThemeView()).first->second;

	if (node.hasAttribute("displayName"))
		view.displayName = resolvePlaceholders(node.attribute("displayName"));
	else if (view.displayName.empty())
		view.displayName = viewKey;

	view.isCustomView = true;

	if (!inherits.empty())
		parseCustomViewBaseClass(root, view, inherits);

	parseView(node, view);
}
