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

#define MINIMUM_THEME_FORMAT_VERSION 3
#define CURRENT_THEME_FORMAT_VERSION 6

void ThemeData::loadFile(const std::string& system, const std::map<std::string, std::string>& sysDataMap, const std::string& path, bool fromFile)
{
	mPaths.push_back(path);

	ThemeException error;
	error.setFiles(mPaths);

	if (fromFile && !Utils::FileSystem::exists(path))
		throw error << "File does not exist!";

	mVersion = 0;
	mViews.clear();

	mSystemThemeFolder = system;

	mVariables.clear();
	mVariables.insert(sysDataMap.cbegin(), sysDataMap.cend());

	mVariables["lang"] = mLanguage;
	mVariables["global.language"] = mLangAndRegion;
	mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());
	mVariables["themePath"] = Utils::FileSystem::getParent(mPaths.back());
	mVariables["region"] = mRegion;
	mVariables["root"] = Utils::FileSystem::getParent(mPaths.back());

	for (auto name : Settings::getInstance()->getSettingsNames())
	{
		if (name.find(".") != std::string::npos)
			continue;

		std::string variableName = "settings." + name;

		SettingType type = Settings::getInstance()->getSettingType(name);
		switch (type)
		{
		case SettingType::String:
			mVariables[variableName] = Settings::getInstance()->getString(name);
			break;
		case SettingType::Bool:
			mVariables[variableName] = Settings::getInstance()->getBool(name) ? "true" : "false";
			break;
		case SettingType::Int:
			mVariables[variableName] = std::to_string(Settings::getInstance()->getInt(name));
			break;
		case SettingType::Float:
			mVariables[variableName] = std::to_string(Settings::getInstance()->getFloat(name));
			break;
		default:
			break;
		}
	}

	for (auto var : mVariables)
	{
		if (var.first == "screen.height" || var.first == "screen.width")
			mEvaluatorVariables[var.first] = Utils::String::toFloat(var.second);
		else if (var.second == "true" || var.second == "false")
			mEvaluatorVariables[var.first] = var.second == "true" ? 1 : 0;
		else
			mEvaluatorVariables[var.first] = var.second;
	}

	pugi::xml_document doc;

	if (fromFile)
	{
		const std::string& xmlData = ThemeFileCache::getInstance().getXmlDocument(path);
		doc.load_buffer(xmlData.c_str(), xmlData.size());
	}
	else
	{
		pugi::xml_parse_result res = fromFile ? doc.load_file(WINSTRINGW(path).c_str()) : doc.load_string(path.c_str());
		if (!res)
			throw error << "XML parsing error: \n    " << res.description();
	}

	pugi::xml_node root = doc.child("theme");
	if (!root)
		throw error << "Missing <theme> tag!";

	// parse version
	mVersion = root.child("formatVersion").text().as_float(-404);
	if (mVersion == -404)
		throw error << "<formatVersion> tag missing!\n   It's either out of date or you need to add <formatVersion>" << CURRENT_THEME_FORMAT_VERSION << "</formatVersion> inside your <theme> tag.";

	if (mVersion < MINIMUM_THEME_FORMAT_VERSION)
		throw error << "Theme uses format version " << mVersion << ". Minimum supported version is " << MINIMUM_THEME_FORMAT_VERSION << ".";

	parseSubsetsDefaults(root);
	parseVariables(root);
	parseTheme(root);

	std::string themeName = Utils::String::toLower(Settings::getInstance()->getString("ThemeSet"));
	if (themeName.find("next-pixel") != std::string::npos || themeName.find("alekfull") != std::string::npos)
	{
		auto systemView = mViews.find("system");
		if (systemView != mViews.cend())
		{
			auto systemcarousel = systemView->second.elements.find("systemcarousel");
			if (systemcarousel != systemView->second.elements.cend())
			{
				auto defaultTransition = systemcarousel->second.properties.find("defaultTransition");
				if (defaultTransition == systemcarousel->second.properties.cend() || defaultTransition->second.s == "instant")
					systemcarousel->second.properties["defaultTransition"] = std::string("fade & slide");
			}
		}
	}

	if (system != "splash" && system != "imageviewer" && system != "default")
	{
		mMenuTheme = nullptr;
		mDefaultTheme = this;
	}
}

std::string ThemeData::resolveSystemVariable(const std::string& systemThemeFolder, const std::string& path)
{
	size_t start_pos = path.find("$");
	if (start_pos == std::string::npos)
		return path;

	std::string result = path;

	start_pos = result.find("$country");
	if (start_pos != std::string::npos)
		result.replace(start_pos, 8, mRegion);

	start_pos = result.find("$language");
	if (start_pos != std::string::npos)
		result.replace(start_pos, 9, mLanguage);

	start_pos = result.find("$system");
	if (start_pos != std::string::npos)
	{
		result.replace(start_pos, 7, systemThemeFolder);

		if (!Utils::FileSystem::exists(result))
		{
			std::string compatibleFolder = systemThemeFolder;

			if (compatibleFolder == "sg-1000")
				compatibleFolder = "sg1000";
			else if (compatibleFolder == "msx")
				compatibleFolder = "msx1";
			else if (compatibleFolder == "atarilynx")
				compatibleFolder = "lynx";
			else if (compatibleFolder == "atarijaguar")
				compatibleFolder = "jaguar";
			else if (compatibleFolder == "gameandwatch")
				compatibleFolder = "gw";
			else if (compatibleFolder == "amiga")
				compatibleFolder = "amiga600";
			else if (compatibleFolder == "amiga500")
				compatibleFolder = "amiga600";
			else if (compatibleFolder == "auto-favorites")
				compatibleFolder = "favorites";
			else if (compatibleFolder == "thomson")
				compatibleFolder = "to8";
			else if (compatibleFolder == "prboom")
				compatibleFolder = "doom";

			if (compatibleFolder != systemThemeFolder)
			{
				result = path;
				result.replace(start_pos, 7, compatibleFolder);
			}
		}
	}

	return result;
}

std::map<std::string, ThemeSet> ThemeData::getThemeSets()
{
	// Later paths win: system themes first, user themes last
	std::vector<std::string> paths;
	for (auto it = Paths::getSystemDataPaths().crbegin(); it != Paths::getSystemDataPaths().crend(); ++it)
		paths.push_back(*it + "/themes");
	paths.push_back(Paths::getThemesPath());
	paths.push_back(Paths::getUserThemesPath());

	std::map<std::string, ThemeSet> sets;

	for (auto path : VectorHelper::distinct(paths, [](auto x)
	         { return x; }))
	{
		if (!Utils::FileSystem::isDirectory(path))
			continue;

		Utils::FileSystem::stringList dirContent = Utils::FileSystem::getDirContent(path);

		for (Utils::FileSystem::stringList::const_iterator it = dirContent.cbegin(); it != dirContent.cend(); ++it)
		{
			if (Utils::String::startsWith(Utils::FileSystem::getFileName(*it), "."))
				continue;

			if (Utils::FileSystem::isDirectory(*it))
			{
				ThemeSet set = { *it };
				sets[set.getName()] = set;
			}
		}
	}

	return sets;
}

std::string ThemeData::getCurrentThemeRootPath()
{
	auto themeSets = ThemeData::getThemeSets();
	if (themeSets.empty())
		return "";

	std::map<std::string, ThemeSet>::const_iterator set = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
	if (set == themeSets.cend())
	{
		// currently selected theme set is missing, so just pick the first available set
		set = themeSets.cbegin();
		Settings::getInstance()->setString("ThemeSet", set->first);
	}

	return set->second.path;
}

std::string ThemeData::getThemeFromCurrentSet(const std::string& system)
{
	std::map<std::string, ThemeSet> themeSets = ThemeData::getThemeSets();
	if (themeSets.empty())
	{
		// no theme sets available
		return "";
	}

	std::map<std::string, ThemeSet>::const_iterator set = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
	if (set == themeSets.cend())
	{
		// currently selected theme set is missing, so just pick the first available set
		set = themeSets.cbegin();
		Settings::getInstance()->setString("ThemeSet", set->first);
	}

	return set->second.getThemePath(system);
}

std::shared_ptr<ThemeData> ThemeData::clone(const std::string& viewName)
{
	auto theme = std::make_shared<ThemeData>();
	theme->mVersion = mVersion;
	theme->mDefaultView = mDefaultView;
	theme->mDefaultTransition = mDefaultTransition;
	theme->mVariables = mVariables;
	theme->mSubsets = mSubsets;
	theme->mColorset = mColorset;
	theme->mIconset = mIconset;
	theme->mMenu = mMenu;
	theme->mSystemview = mSystemview;
	theme->mGamelistview = mGamelistview;
	theme->mSystemThemeFolder = mSystemThemeFolder;
	theme->mLanguage = mLanguage;
	theme->mLangAndRegion = mLangAndRegion;
	theme->mRegion = mRegion;

	if (!viewName.empty())
	{
		auto view = mViews.find(viewName);
		if (view != mViews.cend())
			theme->mViews.insert(viewName, view->second);
	}
	else
		theme->mViews = mViews;

	return theme;
}

bool ThemeData::appendFile(const std::string& path, bool perGameOverride)
{
	mPaths.push_back(path);
	mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

	pugi::xml_document includeDoc;

	try
	{
		const std::string& xmlData = ThemeFileCache::getInstance().getXmlDocument(path);
		includeDoc.load_buffer(xmlData.c_str(), xmlData.size());
	}
	catch (ThemeException& e)
	{
		mPaths.pop_back();

		if (mPaths.size())
			mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

		LOG(LogWarning) << "Error parsing file: \"" << path;
		return false;
	}

	/*
	pugi::xml_parse_result result = includeDoc.load_file(WINSTRINGW(path).c_str());
	if (!result)
	{
	    mPaths.pop_back();

	    if (mPaths.size())
	        mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

	    LOG(LogWarning) << "Error parsing file: \n    " << result.description() << "    from included file \"" << path << "\":\n    ";
	    return false;
	}
	*/

	pugi::xml_node theme = includeDoc.child("theme");
	if (!theme)
	{
		mPaths.pop_back();

		if (mPaths.size())
			mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

		LOG(LogWarning) << "Missing <theme> tag!" << "    from included file \"" << path << "\":\n    ";
		return false;
	}

	mPerGameOverrideTmp = perGameOverride;

	parseVariables(theme);
	parseTheme(theme);

	mPerGameOverrideTmp = false;

	mPaths.pop_back();

	if (mPaths.size())
		mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

	return true;
}

bool ThemeData::parseCustomShader(const ThemeData::ThemeElement* elem, Renderer::ShaderInfo* pShader, const std::string& type)
{
	if (pShader == nullptr)
		return false;

	pShader->path = "";
	pShader->parameters.clear();

	for (auto child : elem->children)
	{
		if (child.second.type == type && child.second.has("path"))
		{
			auto path = child.second.get<std::string>("path");
			if (!path.empty())   // ResourceManager::getInstance()->fileExists(path))
			{
				pShader->path = path;

				for (auto prop : child.second.properties)
				{
					if (prop.first == "pos" || prop.first == "path" || prop.first == "size" || prop.first == "zIndex")
						continue;

					if (prop.second.type != ThemeData::ThemeElement::Property::PropertyType::String)
						continue;

					pShader->parameters[prop.first] = prop.second.s;

					if (prop.first != "enabled_binding" && prop.first.find("_binding") != std::string::npos)
						pShader->parameters[Utils::String::replace(prop.first, "_binding", "")] = "";
				}
			}
		}
	}

	return !pShader->path.empty();
}

void ThemeData::applySelfTheme(GuiComponent* comp, const ThemeElement& elem)
{
	auto theme = std::make_shared<ThemeData>(true);

	ThemeView& view = theme->mViews.insert("default", std::move(ThemeView())).first->second;
	auto element = view.elements.insert(std::pair<std::string, ThemeElement>("default", elem));

	comp->applyTheme(theme, "default", "default", ThemeFlags::ALL);

	// Clear storyboard or they'll be deleted as we use a temporary fake theme...
	element.first->second.mStoryBoards.clear();
}
