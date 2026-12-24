#include "Settings.h"

#include "utils/FileSystemUtil.h"
#include "Log.h"
#include "Scripting.h"
#include "utils/Platform.h"
#include <pugixml/src/pugixml.hpp>
#include <algorithm>
#include <vector>
#include <sys/stat.h>
#include "utils/StringUtil.h"
#include "utils/XmlFile.h"
#include "Paths.h"

Settings* Settings::sInstance = NULL;
static std::string mEmptyString = "";
Delegate<ISettingsChangedEvent> Settings::settingChanged;

// Settings persistence: saveFile() writes only values that differ from the
// defaults, while loadFile() merges the XML over the defaults and migrates old
// preference keys. The type maps and defaults live in SettingsDefaults.cpp;
// saveMap() below is the shared serializer for bool/int/float maps.

IMPLEMENT_STATIC_BOOL_SETTING(DebugText, false)
IMPLEMENT_STATIC_BOOL_SETTING(DebugImage, false)
IMPLEMENT_STATIC_BOOL_SETTING(DebugGrid, false)
IMPLEMENT_STATIC_BOOL_SETTING(DebugMouse, false)
IMPLEMENT_STATIC_BOOL_SETTING(ShowControllerActivity, true)
IMPLEMENT_STATIC_BOOL_SETTING(ShowControllerBattery, true)
IMPLEMENT_STATIC_BOOL_SETTING(DrawClock, true)
IMPLEMENT_STATIC_BOOL_SETTING(ClockMode12, false)
IMPLEMENT_STATIC_BOOL_SETTING(DrawFramerate, false)
IMPLEMENT_STATIC_BOOL_SETTING(UseFileCache, true)
IMPLEMENT_STATIC_BOOL_SETTING(VolumePopup, true)
IMPLEMENT_STATIC_BOOL_SETTING(BackgroundMusic, true)
IMPLEMENT_STATIC_BOOL_SETTING(VSync, true)
IMPLEMENT_STATIC_BOOL_SETTING(PreloadMedias, false)
IMPLEMENT_STATIC_BOOL_SETTING(IgnoreLeadingArticles, false)
IMPLEMENT_STATIC_BOOL_SETTING(ShowFoldersFirst, true)
IMPLEMENT_STATIC_BOOL_SETTING(ScrollLoadMedias, false)
IMPLEMENT_STATIC_INT_SETTING(ScreenSaverTime, 5 * 60 * 1000)
IMPLEMENT_STATIC_INT_SETTING(FpsLimit, 0)

IMPLEMENT_STATIC_BOOL_SETTING(ShowNetworkIndicator, true)

void Settings::updateCachedSetting(const std::string& name)
{
	UPDATE_STATIC_BOOL_SETTING_EX("audio.bgmusic", BackgroundMusic)
	UPDATE_STATIC_BOOL_SETTING(DebugText)
	UPDATE_STATIC_BOOL_SETTING(DebugImage)
	UPDATE_STATIC_BOOL_SETTING(DebugGrid)
	UPDATE_STATIC_BOOL_SETTING(DebugMouse)
	UPDATE_STATIC_BOOL_SETTING(ShowControllerActivity)
	UPDATE_STATIC_BOOL_SETTING(ShowControllerBattery)
	UPDATE_STATIC_BOOL_SETTING(ShowNetworkIndicator)
	UPDATE_STATIC_BOOL_SETTING(DrawClock)
	UPDATE_STATIC_BOOL_SETTING(ClockMode12)
	UPDATE_STATIC_BOOL_SETTING(DrawFramerate)
	UPDATE_STATIC_BOOL_SETTING(UseFileCache)
	UPDATE_STATIC_BOOL_SETTING(ScrollLoadMedias)
	UPDATE_STATIC_BOOL_SETTING(VolumePopup)
	UPDATE_STATIC_BOOL_SETTING(VSync)
	UPDATE_STATIC_BOOL_SETTING(PreloadMedias)
	UPDATE_STATIC_BOOL_SETTING(IgnoreLeadingArticles)
	UPDATE_STATIC_BOOL_SETTING(ShowFoldersFirst)
	UPDATE_STATIC_INT_SETTING(ScreenSaverTime)
	UPDATE_STATIC_INT_SETTING(FpsLimit)

	if (name == "HiddenSystems")
	{
		mHiddenSystems.clear();

		for (const auto& hiddenSystem : Utils::String::split(mStringMap["HiddenSystems"], ';'))
			if (mHiddenSystems.find(hiddenSystem) == mHiddenSystems.cend())
				mHiddenSystems.insert(hiddenSystem);
	}

	if (mLoaded)
		settingChanged.invoke([name](ISettingsChangedEvent* c)
		    { c->onSettingChanged(name); });
}

// these values are NOT saved to es_settings.xml
// since they're set through command-line arguments, and not the in-program settings menu
std::vector<const char*> settings_dont_save{ // NOLINT
	"Debug",
	"DebugText",
	"DebugImage",
	"DebugGrid",
	"DebugMouse",
	"ForceKid",
	"ForceKiosk",
	"IgnoreGamelist",
	"HideConsole",
	"ShowExit",
	"ExitOnRebootRequired",
	"AlternateSplashScreen",
	"SplashScreen",
	"SplashScreenProgress",
	// { "VSync" },
	"FullscreenBorderless",
	"Windowed",
	"WindowWidth",
	"WindowHeight",
	"ScreenWidth",
	"ScreenHeight",
	"ScreenOffsetX",
	"ScreenOffsetY",
	"ScreenRotate",
	"MonitorID",
	"PackGamelists",
	"BuildMultiDiskContentCache"
};

Settings::Settings() : mLoaded(false)
{
	setDefaults();
	loadFile();
	mLoaded = true;
}

Settings* Settings::getInstance()
{
	if (sInstance == NULL)   // NOLINT
		sInstance = new Settings();

	return sInstance;
}

template <typename K, typename V>
void saveMap(pugi::xml_node& node, std::map<K, V>& map, const char* type, std::map<K, V>& defaultMap, V defaultValue)
{
	for (auto iter = map.cbegin(); iter != map.cend(); iter++)
	{
		// key is on the "don't save" list, so don't save it
		if (std::find(settings_dont_save.cbegin(), settings_dont_save.cend(), iter->first) != settings_dont_save.cend())
			continue;

		auto def = defaultMap.find(iter->first);
		if (def != defaultMap.cend() && def->second == iter->second)
			continue;

		if (def == defaultMap.cend() && iter->second == defaultValue)
			continue;

		pugi::xml_node parent_node = node.append_child(type);
		parent_node.append_attribute("name").set_value(iter->first.c_str());
		parent_node.append_attribute("value").set_value(iter->second);
	}
}

bool Settings::saveFile()
{
	if (!mWasChanged)
		return false;

	mWasChanged = false;

	LOG(LogDebug) << "Settings::saveFile() : Saving Settings to file.";

	const std::string path = Paths::getConfigPath() + "/es_settings.cfg";

	pugi::xml_document doc;

	pugi::xml_node config = doc.append_child("config");   // root element

	saveMap<std::string, bool>(config, mBoolMap, "bool", mDefaultBoolMap, false);
	saveMap<std::string, int>(config, mIntMap, "int", mDefaultIntMap, 0);
	saveMap<std::string, float>(config, mFloatMap, "float", mDefaultFloatMap, 0);

	// saveMap<std::string, std::string>(config, mStringMap, "string");
	for (auto iter = mStringMap.cbegin(); iter != mStringMap.cend(); iter++)
	{
		// key is on the "don't save" list, so don't save it
		if (std::find(settings_dont_save.cbegin(), settings_dont_save.cend(), iter->first) != settings_dont_save.cend())
			continue;

		// Value is not known, and empty, don't save it
		auto def = mDefaultStringMap.find(iter->first);
		if (def == mDefaultStringMap.cend() && iter->second.empty())
			continue;

		// Value is know and has default value, don't save it
		if (def != mDefaultStringMap.cend() && def->second == iter->second)
			continue;

		pugi::xml_node node = config.append_child("string");
		node.append_attribute("name").set_value(iter->first.c_str());
		node.append_attribute("value").set_value(iter->second.c_str());
	}

	// Readable only by the owner: it holds scraper and IGDB credentials
	if (!Utils::FileSystem::replaceXml(path, doc, Utils::FileSystem::FileKind::Private))
	{
		LOG(LogError) << "Unable to save " << path;
		mWasChanged = true;   // to try again the next time
		return false;
	}

	Scripting::fireEvent("config-changed");
	Scripting::fireEvent("settings-changed");

	return true;
}

void Settings::loadFile()
{
	const std::string path = Paths::getConfigPath() + "/es_settings.cfg";
	if (!Utils::FileSystem::exists(path))
		return;

	// Protect the credentials already stored by older versions.
	chmod(path.c_str(), S_IRUSR | S_IWUSR);

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(WINSTRINGW(path).c_str());
	if (!result)
	{
		LOG(LogError) << "Could not parse Settings file!\n   " << result.description();
		return;
	}

	pugi::xml_node root = doc;

	pugi::xml_node config = doc.child("config");
	if (config)
		root = config;

	for (pugi::xml_node node = root.child("bool"); node; node = node.next_sibling("bool"))
		setBool(node.attribute("name").as_string(), node.attribute("value").as_bool());
	for (pugi::xml_node node = root.child("int"); node; node = node.next_sibling("int"))
		setInt(node.attribute("name").as_string(), node.attribute("value").as_int());
	for (pugi::xml_node node = root.child("float"); node; node = node.next_sibling("float"))
		setFloat(node.attribute("name").as_string(), node.attribute("value").as_float());
	for (pugi::xml_node node = root.child("string"); node; node = node.next_sibling("string"))
		setString(node.attribute("name").as_string(), node.attribute("value").as_string());

	// Migrate old preferences
	auto it = mBoolMap.find("UseCustomCollectionsSystem");
	if (it != mBoolMap.cend())
	{
		if (it->second == false)
			mStringMap["UseCustomCollectionsSystemEx"] = "false";

		mBoolMap.erase(it);
	}

	mWasChanged = false;
}

// Print a warning message if the setting we're trying to get doesn't already exist in the map, then return the value in the map.
#define SETTINGS_GETSET(type, mapName, getMethodName, setMethodName, defaultValue)                                    \
	type Settings::getMethodName(const std::string& name)                                                             \
	{                                                                                                                 \
		auto it = mapName.find(name);                                                                                 \
		if (it == mapName.cend())                                                                                     \
			return defaultValue;                                                                                      \
                                                                                                                      \
		return it->second;                                                                                            \
	}                                                                                                                 \
	bool Settings::setMethodName(const std::string& name, type value)                                                 \
	{                                                                                                                 \
		if (mapName.count(name) == 0 || mapName[name] != value)                                                       \
		{                                                                                                             \
			mapName[name] = value;                                                                                    \
			if (std::find(settings_dont_save.cbegin(), settings_dont_save.cend(), name) == settings_dont_save.cend()) \
				mWasChanged = true;                                                                                   \
			updateCachedSetting(name);                                                                                \
			return true;                                                                                              \
		}                                                                                                             \
		return false;                                                                                                 \
	}

SETTINGS_GETSET(bool, mBoolMap, getBool, setBool, false);
SETTINGS_GETSET(int, mIntMap, getInt, setInt, 0);
SETTINGS_GETSET(float, mFloatMap, getFloat, setFloat, 0.0f);

std::string Settings::getString(const std::string& name)
{
	auto it = mStringMap.find(name);
	if (it == mStringMap.cend())
		return mEmptyString;

	return it->second;
}

bool Settings::setString(const std::string& name, const std::string& value)
{
	if (mStringMap.count(name) == 0 || mStringMap[name] != value)
	{
		if (value == "" && mStringMap.count(name) == 0)
			return false;

		mStringMap[name] = value;

		if (std::find(settings_dont_save.cbegin(), settings_dont_save.cend(), name) == settings_dont_save.cend())
			mWasChanged = true;

		updateCachedSetting(name);
		return true;
	}

	return false;
}

SettingType Settings::getSettingType(const std::string& name)
{
	if (mStringMap.find(name) != mStringMap.cend())
		return SettingType::String;

	if (mBoolMap.find(name) != mBoolMap.cend())
		return SettingType::Bool;

	if (mIntMap.find(name) != mIntMap.cend())
		return SettingType::Int;

	if (mFloatMap.find(name) != mFloatMap.cend())
		return SettingType::Float;

	return SettingType::Unknown;
}

std::vector<std::string> Settings::getSettingsNames()
{
	std::vector<std::string> ret;

	for (const auto& item : mStringMap)
		ret.push_back(item.first);

	for (const auto& item : mBoolMap)
		ret.push_back(item.first);

	for (const auto& item : mIntMap)
		ret.push_back(item.first);

	for (const auto& item : mFloatMap)
		ret.push_back(item.first);

	return ret;
}
