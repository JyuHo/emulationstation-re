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
	else if (val.find("${") != std::string::npos || val.find('=') != std::string::npos || val.find('>') != std::string::npos || val.find('<') != std::string::npos)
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

	for (pugi::xml_node source = root.child("include"); source; source = source.next_sibling("include"))
	{
		// the DOM is shared by the systems (ThemeFileCache): change a copy of the include
		pugi::xml_document includeDocument;
		pugi::xml_node node = includeDocument.append_copy(source);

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
