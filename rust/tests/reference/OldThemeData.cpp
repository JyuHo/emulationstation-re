// The C++ code that es-utils/src/theme.rs replaced.
#include "OldThemeData.h"

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include <SystemConf.h>   // not the one of this folder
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

#define MINIMUM_THEME_FORMAT_VERSION 3
#define CURRENT_THEME_FORMAT_VERSION 6

void OldThemeException::setFiles(const std::deque<std::string>& files)
{
	*this << "from theme \"" << files.front() << "\"\n";
	for (auto it = files.cbegin() + 1; it != files.cend(); it++)
		*this << "  (from included file \"" << (*it) << "\")\n";
	*this << "    ";
}

// The cache of the files is not needed here
static std::shared_ptr<const Utils::Xml::Document> readThemeFile(const std::string& path)
{
	auto document = std::make_shared<Utils::Xml::Document>();
	std::string error;
	document->parse(Utils::FileSystem::readAllText(path), error);
	return document;
}

std::set<std::string> OldThemeData::sSupportedItemTemplate{ "imagegrid", "carousel", "gamecarousel", "textlist" };
std::set<std::string> OldThemeData::sSupportedViews{ "system", "basic", "detailed", "grid", "video", "gamecarousel", "menu", "screen", "splash" };
std::set<std::string> OldThemeData::sSupportedFeatures{ "video", "carousel", "gamecarousel", "z-index", "visible", "manufacturer" };


std::map<std::string, std::string> OldThemeData::sBaseClasses{
	{ "clock", "text" },
	{ "batteryText", "text" },
	{ "batteryIcon", "image" },
	{ "networkIcon", "image" },
	{ "webimage", "image" }
};

std::map<std::string, std::map<std::string, OldThemeData::ElementPropertyType>> OldThemeData::sElementMap{
#include "OldThemeElements.inc"
};

std::string OldThemeData::resolvePlaceholders(const std::string& text)
{
	return mVariables.resolvePlaceholders(text);
}

OldThemeData::OldThemeData(bool temporary)
{
	mPerGameOverrideTmp = false;
	mVersion = 0;

	if (temporary)
		return;

	mColorset = Settings::getInstance()->getString("ThemeColorSet");
	mIconset = Settings::getInstance()->getString("ThemeIconSet");
	mMenu = Settings::getInstance()->getString("ThemeMenu");
	mSystemview = Settings::getInstance()->getString("ThemeSystemView");
	mGamelistview = Settings::getInstance()->getString("ThemeGamelistView");
	mRegion = Settings::getInstance()->getString("ThemeRegionName");
	if (mRegion.empty())
		mRegion = "eu";

	std::string language = SystemConf::getInstance()->get("system.language");

	mLangAndRegion = language;
	if (mLangAndRegion.empty())
		mLangAndRegion = "en";

	if (!language.empty())
	{
		auto shortNameDivider = language.find('_');
		if (shortNameDivider != std::string::npos)
			language = Utils::String::toLower(language.substr(0, shortNameDivider));
	}

	if (language.empty())
		language = "en";

	mLanguage = Utils::String::toLower(language);
}


std::string OldThemeVariables::resolvePlaceholders(const std::string& text) const
{
	std::string result;
	result.reserve(text.size());

	std::string_view view(text);
	size_t pos = 0;

	while (true)
	{
		size_t start = view.find("${", pos);
		if (start == std::string_view::npos)
		{
			result.append(view.substr(pos));
			break;
		}

		result.append(view.substr(pos, start - pos));

		size_t end = view.find('}', start + 2);
		if (end == std::string_view::npos)
		{
			result.append(view.substr(start));
			break;
		}

		std::string_view varName = view.substr(start + 2, end - (start + 2));

		auto it = this->find(varName);
		if (it != this->cend())
			result.append(it->second);

		pos = end + 1;
	}

	return result;
}

void OldThemeData::loadFile(const std::string& system, const std::map<std::string, std::string>& sysDataMap, const std::string& path, bool fromFile)
{
	mPaths.push_back(path);

	OldThemeException error;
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

	for (const auto& name : Settings::getInstance()->getSettingsNames())
	{
		if (name.find('.') != std::string::npos)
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

	for (const auto& var : mVariables)
	{
		if (var.first == "screen.height" || var.first == "screen.width")
			mEvaluatorVariables[var.first] = Utils::String::toFloat(var.second);
		else if (var.second == "true" || var.second == "false")
			mEvaluatorVariables[var.first] = var.second == "true" ? 1 : 0;
		else
			mEvaluatorVariables[var.first] = var.second;
	}

	Utils::Xml::Document doc;
	std::shared_ptr<const Utils::Xml::Document> sharedDoc;   // from the cache, read-only

	if (fromFile)
		sharedDoc = readThemeFile(path);
	else
	{
		std::string parsingError;
		if (!doc.parse(path, parsingError))
			throw error << "XML parsing error: \n    " << parsingError;
	}

	Utils::Xml::Node root = (sharedDoc ? *sharedDoc : doc).root().child("theme");
	if (!root)
		throw error << "Missing <theme> tag!";

	// parse version
	const std::string version = root.child("formatVersion").text();
	mVersion = version.empty() ? -404 : std::strtof(version.c_str(), nullptr);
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
}

std::string OldThemeData::resolveSystemVariable(const std::string& systemThemeFolder, const std::string& path)
{
	size_t start_pos = path.find('$');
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
		const std::string translated = result;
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
				result = translated;   // it was "path", where $country and $language are not replaced
				result.replace(start_pos, 7, compatibleFolder);
			}
		}
	}

	return result;
}

std::shared_ptr<OldThemeData> OldThemeData::clone(const std::string& viewName)
{
	auto theme = std::make_shared<OldThemeData>();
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

// appendFile() reads an included theme file into this theme. The document comes
// from ThemeFileCache, parsed once and shared by every system: it is read-only
// here. A file that does not parse comes back empty and fails on the missing
// <theme> tag. mPaths and currentPath follow the include, restored on failure.
bool OldThemeData::appendFile(const std::string& path, bool perGameOverride)
{
	// a file that includes itself, even through others, would never end
	const auto isSameFile = [file = std::filesystem::path(path).lexically_normal()](const std::string& other)
	{ return std::filesystem::path(other).lexically_normal() == file; };
	if (std::ranges::any_of(mPaths, isSameFile))
	{
		LOG(LogWarning) << "Theme file \"" << path << "\" includes itself: ignored";
		return false;
	}

	mPaths.push_back(path);
	mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

	std::shared_ptr<const Utils::Xml::Document> includeDoc;   // from the cache, read-only

	try
	{
		includeDoc = readThemeFile(path);
	}
	catch (OldThemeException& e)
	{
		mPaths.pop_back();

		if (mPaths.size())
			mVariables["currentPath"] = Utils::FileSystem::getParent(mPaths.back());

		LOG(LogWarning) << "Error parsing file: \"" << path;
		return false;
	}

	Utils::Xml::Node theme = includeDoc->root().child("theme");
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
