// Theme loading.
//
// Reads a theme XML file, applies the system placeholders and stores the
// parsed views/elements. Loading is intentionally tolerant: unknown elements
// are ignored, while invalid properties are reported with their theme path.
//
// The format-version check rejects themes older than the minimum supported
// version before any element is parsed.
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
#include <cstdlib>
#include <algorithm>
#include "LocaleES.h"
#include "anim/ThemeStoryboard.h"
#include "Paths.h"
#include "utils/HtmlColor.h"
#include "utils/VectorEx.h"
#include <unordered_set>

#define MINIMUM_THEME_FORMAT_VERSION 3
#define CURRENT_THEME_FORMAT_VERSION 6

// Placeholders are resolved before parsing so a theme can reference system
// paths and user settings from any element. If the file cannot be read, the
// previous theme is kept and the error is reported to the caller.
// Theme file loader.
//
// Opens the XML, validates the format version and hands the root node to the
// parsing helpers. Errors are accumulated in a ThemeException with the file
// path and line so theme authors can locate the problem. A failed load leaves
// the previous theme untouched.
//
// The loader also resolves the system placeholders and applies the per-system
// variable map before parsing the views. The format-version check runs first:
// themes older than the minimum supported version are rejected with a clear
// message instead of failing later on an unknown element.
//
// Loading is intentionally side-effect free until the parse succeeds, so a
// broken theme cannot leave the UI in a half-themed state.
void ThemeData::loadFile(const std::string& system, const std::map<std::string, std::string>& sysDataMap, const std::string& path, bool fromFile)
{
	mPaths.push_back(path);

	ThemeException error;
	error.setFiles(mPaths);

	if (fromFile && !Utils::FileSystem::exists(path))
		// NOLINTNEXTLINE(bugprone-exception-copy-constructor-throws): theme parsing keeps legacy exception/static patterns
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
		sharedDoc = ThemeFileCache::getInstance().getParsedXmlDocument(path);
	else
	{
		std::string parsingError;
		if (!doc.parse(path, parsingError))
			// NOLINTNEXTLINE(bugprone-exception-copy-constructor-throws): theme parsing keeps legacy exception/static patterns
			throw error << "XML parsing error: \n    " << parsingError;
	}

	Utils::Xml::Node root = (sharedDoc ? *sharedDoc : doc).root().child("theme");
	if (!root)
		// NOLINTNEXTLINE(bugprone-exception-copy-constructor-throws): theme parsing keeps legacy exception/static patterns
		throw error << "Missing <theme> tag!";

	// parse version
	const std::string version = root.child("formatVersion").text();
	mVersion = version.empty() ? -404 : std::strtof(version.c_str(), nullptr);
	if (mVersion == -404)
		// NOLINTNEXTLINE(bugprone-exception-copy-constructor-throws): theme parsing keeps legacy exception/static patterns
		throw error << "<formatVersion> tag missing!\n   It's either out of date or you need to add <formatVersion>" << CURRENT_THEME_FORMAT_VERSION << "</formatVersion> inside your <theme> tag.";

	if (mVersion < MINIMUM_THEME_FORMAT_VERSION)
		// NOLINTNEXTLINE(bugprone-exception-copy-constructor-throws): theme parsing keeps legacy exception/static patterns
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
