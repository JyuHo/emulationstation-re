#include "ThemeData.h"

#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "components/NinePatchComponent.h"
#include "components/VideoVlcComponent.h"
#include "components/PostProcessShaderComponent.h"
#include "components/StackPanelComponent.h"
#include "components/ClockComponent.h"
#include "components/NetworkIconComponent.h"
#include "components/BatteryIconComponent.h"
#include "components/BatteryTextComponent.h"
#include "components/WebImageComponent.h"
#include "components/RatingComponent.h"
#include "components/RectangleComponent.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Platform.h"
#include "Log.h"
#include "Settings.h"
#include "SystemConf.h"
#include <algorithm>
#include "LocaleES.h"
#include "anim/ThemeStoryboard.h"
#include "Paths.h"
#include "utils/HtmlColor.h"
#include "utils/VectorEx.h"
#include <unordered_set>

bool ThemeData::isFirstSubset(const pugi::xml_node& node)
{
	const std::string subsetToFind = resolvePlaceholders(node.attribute("subset").as_string());
	const std::string name = node.attribute("name").as_string();

	for (const auto& it : mSubsets)
		if (it.subset == subsetToFind)
			return it.name == name;

	return false;
}

bool ThemeData::parseSubset(const pugi::xml_node& node)
{
	if (!node.attribute("subset"))
		return true;

	const std::string subsetAttr = resolvePlaceholders(node.attribute("subset").as_string());
	const std::string nameAttr = resolvePlaceholders(node.attribute("name").as_string());

	if (!subsetAttr.empty())
	{
		std::string displayNameAttr = resolvePlaceholders(node.attribute("displayName").as_string());
		if (displayNameAttr.empty())
			displayNameAttr = nameAttr;

		std::string subSetDisplayNameAttr = resolvePlaceholders(node.attribute("subSetDisplayName").as_string());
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

			std::string appliesToAttr = resolvePlaceholders(node.attribute("appliesTo").as_string());
			if (!appliesToAttr.empty())
			    subSet.appliesTo = Utils::String::splitAny(appliesToAttr, ", ", true);
			    */
			mSubsets.emplace_back(subsetAttr, nameAttr, displayNameAttr, subSetDisplayNameAttr);

			std::string appliesToAttr = resolvePlaceholders(node.attribute("appliesTo").as_string());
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

void ThemeData::parseInclude(const pugi::xml_node& node)
{
	if (!parseFilterAttributes(node))
		return;

	if (!parseSubset(node))
		return;

	std::string relPath = resolvePlaceholders(node.text().as_string());
	if (relPath.empty())
		return;

	std::string path = Utils::FileSystem::resolveRelativePath(resolveSystemVariable(mSystemThemeFolder, relPath), Utils::FileSystem::getParent(mPaths.back()), true);

	if (!ResourceManager::getInstance()->fileExists(path))
	{
		if (relPath.find("$") != std::string::npos && relPath.find("${") == std::string::npos)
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
	/*
	mPaths.push_back(path);

	pugi::xml_document includeDoc;
	pugi::xml_parse_result result = includeDoc.load_file(WINSTRINGW(path).c_str());
	if (!result)
	{
	    LOG(LogWarning) << "Error parsing file: \n    " << result.description() << "    from included file \"" << relPath << "\":\n    ";
	    return;
	}

	pugi::xml_node theme = includeDoc.child("theme");
	if (!theme)
	{
	    LOG(LogWarning) << "Missing <theme> tag!" << "    from included file \"" << relPath << "\":\n    ";
	    return;
	}

	parseVariables(theme);
	parseTheme(theme);

	mPaths.pop_back();
	*/
}

void ThemeData::parseFeature(const pugi::xml_node& node)
{
	if (!node.attribute("supported"))
	{
		LOG(LogWarning) << "Feature missing \"supported\" attribute!";
		return;
	}

	if (!parseFilterAttributes(node))
		return;

	const std::string supportedAttr = node.attribute("supported").as_string();

	if (supportedAttr == "manufacturer")
	{
		auto it = mVariables.find("system.manufacturer");
		if (it == mVariables.cend() || (*it).second.empty())
			return;
	}

	if (sSupportedFeatures.find(supportedAttr) != sSupportedFeatures.cend())
		parseViews(node);
}

void ThemeData::parseVariable(const pugi::xml_node& node)
{
	std::string key = node.name();
	if (key.empty())
		return;

	if (!parseFilterAttributes(node))
		return;

	std::string val = node.text().as_string();

	if (key == "variable" && node.attribute("name") && node.attribute("value"))
	{
		key = node.attribute("name").as_string();
		val = resolvePlaceholders(node.attribute("value").as_string());
	}

	if (val == "true" || val == "false")
	{
		mVariables[key] = val;
		mEvaluatorVariables[key] = val == "true" ? 1 : 0;
	}
	else if (val.find("${") != std::string::npos || val.find("=") != std::string::npos || val.find(">") != std::string::npos || val.find("<") != std::string::npos)
	{
		try
		{
			auto ret = Utils::MathExpr::evaluate(val.c_str(), &mEvaluatorVariables);
			mEvaluatorVariables[key] = ret;

			if (ret.isString())
				mVariables[key] = ret.toString();
			else
				mVariables[key] = std::to_string(ret.toNumber());   // ? "true" : "false";
		}
		catch (std::domain_error& e)
		{
			val = resolvePlaceholders(val.c_str());

			mVariables[key] = val;
			mEvaluatorVariables[key] = val;
		}
	}
	else
	{
		val = resolvePlaceholders(val.c_str());

		mVariables[key] = val;
		mEvaluatorVariables[key] = val;
	}
}

void ThemeData::parseVariables(const pugi::xml_node& root)
{
	// ThemeException error;
	// error.setFiles(mPaths);

	for (pugi::xml_node variables = root.child("variables"); variables; variables = variables.next_sibling("variables"))
	{
		if (!parseFilterAttributes(variables))
			continue;

		for (pugi::xml_node_iterator it = variables.begin(); it != variables.end(); ++it)
			parseVariable(*it);
	}
}

void ThemeData::parseTheme(const pugi::xml_node& root)
{
	if (root.attribute("defaultView"))
		mDefaultView = root.attribute("defaultView").as_string();

	if (root.attribute("defaultTransition"))
		mDefaultTransition = root.attribute("defaultTransition").as_string();

	if (mVersion <= 6)
	{
		// Unfortunately, recalbox does not do things in order, features have to be loaded after
		for (pugi::xml_node node = root.child("include"); node; node = node.next_sibling("include"))
			parseInclude(node);

		for (pugi::xml_node node = root.child("view"); node; node = node.next_sibling("view"))
			parseViewElement(node);

		for (pugi::xml_node node = root.child("customView"); node; node = node.next_sibling("customView"))
			parseCustomView(node, root);

		// Unfortunately, recalbox & retropie don't process elements in order, features have to be loaded last
		for (pugi::xml_node node = root.child("feature"); node; node = node.next_sibling("feature"))
			parseFeature(node);
	}
	else
	{
		parseSubsetsDefaults(root);

		for (pugi::xml_node node = root.first_child(); node; node = node.next_sibling())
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

void ThemeData::parseSubsetsDefaults(const pugi::xml_node& root)
{
	for (pugi::xml_node node = root.child("subset"); node; node = node.next_sibling("subset"))
	{
		const std::string name = node.attribute("name").as_string();
		if (name.empty())
			continue;

		if (!parseFilterAttributes(node))
		{
			if (mSubsetDefault.find(name) == mSubsetDefault.cend())
				mSubsetDefault[name] = "undefined";

			continue;
		}

		for (pugi::xml_node child = node.child("include"); child; child = child.next_sibling("include"))
		{
			if (!parseFilterAttributes(child))
				continue;

			const std::string defaultValue = child.attribute("name").as_string();
			if (!defaultValue.empty())
			{
				mSubsetDefault[name] = defaultValue;
				break;
			}
		}
	}
}

void ThemeData::parseSubsetElement(const pugi::xml_node& root)
{
	if (!parseFilterAttributes(root))
		return;

	const std::string name = root.attribute("name").as_string();
	const std::string displayName = resolvePlaceholders(root.attribute("displayName").as_string());
	const std::string appliesTo = root.attribute("appliesTo").as_string();

	for (pugi::xml_node node = root.child("include"); node; node = node.next_sibling("include"))
	{
		node.remove_attribute("subset");
		node.append_attribute("subset") = name.c_str();

		if (!appliesTo.empty())
		{
			node.remove_attribute("appliesTo");
			node.append_attribute("appliesTo") = appliesTo.c_str();
		}

		if (!displayName.empty())
		{
			node.remove_attribute("subSetDisplayName");
			node.append_attribute("subSetDisplayName") = displayName.c_str();
		}

		parseInclude(node);
	}
}

void ThemeData::parseViews(const pugi::xml_node& root)
{
	// ThemeException error;
	// error.setFiles(mPaths);

	// parse views
	for (pugi::xml_node node = root.child("view"); node; node = node.next_sibling("view"))
		parseViewElement(node);
}

void ThemeData::parseView(const pugi::xml_node& root, ThemeView& view, bool overwriteElements)
{
	// ThemeException error;
	// error.setFiles(mPaths);

	if (!parseFilterAttributes(root))
		return;

	if (root.attribute("extraTransition"))
		view.extraTransition = root.attribute("extraTransition").as_string();

	if (root.attribute("extraTransitionSpeed"))
		view.extraTransitionSpeed = Utils::String::toFloat(root.attribute("extraTransitionSpeed").as_string());

	if (root.attribute("extraTransitionDirection"))
		view.extraTransitionDirection = root.attribute("extraTransitionDirection").as_string();

	for (pugi::xml_node node = root.first_child(); node; node = node.next_sibling())
	{
		if (!node.attribute("name"))
		{
			// if (_autoExtraTypes.find(node.name()) == _autoExtraTypes.cend())
			{
				LOG(LogWarning) << "Element of type \"" << node.name() << "\" missing \"name\" attribute!";
				continue;
			}
			/*else
			{
			    static int _nExtraNameIndex = 0;

			    // If it's an automatic extra, then add fake temporary name
			    auto idx = _nExtraNameIndex++;
			    node.append_attribute("name").set_value(("extra" + std::to_string(idx)).c_str());
			}*/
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
		const std::string nameAttr = node.attribute("name").as_string();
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

bool ThemeData::parseLanguage(const pugi::xml_node& node)
{
	if (!node.attribute("lang"))
		return true;

	const std::string nameAttr = Utils::String::toLower(node.attribute("lang").as_string());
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

bool ThemeData::parseRegion(const pugi::xml_node& node)
{
	if (!node.attribute("region"))
		return true;

	const std::string nameAttr = Utils::String::toLower(node.attribute("region").as_string());
	if (nameAttr.empty() || nameAttr == "default")
		return true;

	bool add = true;

	for (auto sb : mSubsets)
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
