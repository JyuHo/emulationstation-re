#include "ThemeData.h"
#include "utils/XmlDocument.h"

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

bool ThemeData::isFirstSubset(const Utils::Xml::Node& node)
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
void ThemeData::parseInclude(const Utils::Xml::Node& node)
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
void ThemeData::parseFeature(const Utils::Xml::Node& node)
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
void ThemeData::parseVariable(const Utils::Xml::Node& node)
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

void ThemeData::parseVariables(const Utils::Xml::Node& root)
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
void ThemeData::parseSubsetsDefaults(const Utils::Xml::Node& root)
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
void ThemeData::parseSubsetElement(const Utils::Xml::Node& root)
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
bool ThemeData::parseLanguage(const Utils::Xml::Node& node)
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
bool ThemeData::parseRegion(const Utils::Xml::Node& node)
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
