#include "Settings.h"

#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "Log.h"
#include "Scripting.h"
#include "utils/Platform.h"
#include <algorithm>
#include <vector>
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "Paths.h"

Settings* Settings::sInstance = NULL;
static std::string mEmptyString = "";
Delegate<ISettingsChangedEvent> Settings::settingChanged;

// Settings persistence: saveFile() writes only values that differ from the
// defaults, while loadFile() merges the XML over the defaults and migrates old
// preference keys. The file itself is read and written in Rust
// (rust/es-utils/src/settings.rs). The type maps and defaults live in
// SettingsDefaults.cpp.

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

// Adds the values to write: those that are not the default ones, and not on the "don't save" list
template <typename V, typename F>
static void addChanged(std::vector<EsSetting>& settings, const std::map<std::string, V>& map, const std::map<std::string, V>& defaultMap, F toSetting)
{
	for (const auto& [name, value] : map)
	{
		if (std::find(settings_dont_save.cbegin(), settings_dont_save.cend(), name) != settings_dont_save.cend())
			continue;

		auto def = defaultMap.find(name);
		if (value == (def != defaultMap.cend() ? def->second : V()))
			continue;

		EsSetting setting = toSetting(value);
		setting.name = Utils::RustText::view(name);
		settings.push_back(setting);
	}
}

bool Settings::saveFile()
{
	if (!mWasChanged)
		return false;

	mWasChanged = false;

	LOG(LogDebug) << "Settings::saveFile() : Saving Settings to file.";

	const std::string path = Paths::getConfigPath() + "/es_settings.cfg";

	std::vector<EsSetting> settings;
	addChanged(settings, mBoolMap, mDefaultBoolMap, [](bool value)
	    { return EsSetting{ {}, {}, value ? 1.0 : 0.0, ES_SETTING_BOOL }; });
	addChanged(settings, mIntMap, mDefaultIntMap, [](int value)
	    { return EsSetting{ {}, {}, static_cast<double>(value), ES_SETTING_INT }; });
	addChanged(settings, mFloatMap, mDefaultFloatMap, [](float value)
	    { return EsSetting{ {}, {}, value, ES_SETTING_FLOAT }; });
	addChanged(settings, mStringMap, mDefaultStringMap, [](const std::string& value)
	    { return EsSetting{ {}, Utils::RustText::view(value), 0.0, ES_SETTING_TEXT }; });

	// Readable only by the owner: it holds scraper and IGDB credentials
	if (!es_settings_save(Utils::RustText::view(path), settings.data(), settings.size()))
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

	std::string error;
	const bool loaded = es_settings_read(Utils::RustText::view(path), this, [](void* out, const EsSetting* setting)
	    {
		    auto settings = static_cast<Settings*>(out);
		    const std::string name = Utils::RustText::text(setting->name);
		    if (setting->kind == ES_SETTING_BOOL)
			    settings->setBool(name, setting->number != 0);
		    else if (setting->kind == ES_SETTING_INT)
			    settings->setInt(name, static_cast<int>(setting->number));
		    else if (setting->kind == ES_SETTING_FLOAT)
			    settings->setFloat(name, static_cast<float>(setting->number));
		    else
			    settings->setString(name, Utils::RustText::text(setting->text)); }, &error, Utils::RustText::append);
	if (!loaded)
	{
		LOG(LogError) << "Could not parse Settings file!\n   " << error;
		return;
	}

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
