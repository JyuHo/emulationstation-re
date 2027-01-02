#include "Settings.h"

#include "es_rust_settings.h"
#include "utils/FileSystemUtil.h"
#include "Log.h"
#include "Scripting.h"
#include "utils/Platform.h"
#include <vector>
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "Paths.h"

using Utils::RustText::view;

Settings* Settings::sInstance = NULL;
Delegate<ISettingsChangedEvent> Settings::settingChanged;

// Rust has the values, those that they have at first, and what is written
// (rust/es-utils/src/setting_values.rs). The copies that are read at each frame
// are here, with those who want to know when a setting changes.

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

		for (const auto& hiddenSystem : Utils::String::split(getString("HiddenSystems"), ';'))
			mHiddenSystems.insert(hiddenSystem);
	}

	if (mLoaded)
		settingChanged.invoke([name](ISettingsChangedEvent* c)
		    { c->onSettingChanged(name); });
}

Settings::Settings()
    : mValues(es_settings_new(Utils::Platform::getTotalSystemMemory()))
{
	es_settings_share(mValues);
	loadFile();
	mLoaded = true;
}

Settings* Settings::getInstance()
{
	if (sInstance == NULL)   // NOLINT
		sInstance = new Settings();

	return sInstance;
}

bool Settings::saveFile()
{
	const std::string path = Paths::getConfigPath() + "/es_settings.cfg";

	// Readable only by the owner: it holds scraper and IGDB credentials
	const EsSettingsSaved saved = es_settings_save(mValues, view(path));
	if (saved == ES_SETTINGS_FAILED)
		LOG(LogError) << "Unable to save " << path;
	if (saved != ES_SETTINGS_SAVED)
		return false;

	LOG(LogDebug) << "Settings::saveFile() : Settings saved to file.";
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
	std::vector<std::string> names;
	if (!es_settings_load(mValues, view(path), &names, Utils::RustText::addItem, &error, Utils::RustText::append))
		LOG(LogError) << "Could not parse Settings file!\n   " << error;
	for (const auto& name : names)
		updateCachedSetting(name);
}

bool Settings::set(const EsSetting& setting)
{
	if (!es_settings_set(mValues, &setting))
		return false;

	updateCachedSetting(Utils::RustText::text(setting.name));
	return true;
}

bool Settings::getBool(const std::string& name)
{
	return es_settings_number(mValues, ES_SETTING_BOOL, view(name)) != 0;
}

int Settings::getInt(const std::string& name)
{
	return static_cast<int>(es_settings_number(mValues, ES_SETTING_INT, view(name)));
}

float Settings::getFloat(const std::string& name)
{
	return static_cast<float>(es_settings_number(mValues, ES_SETTING_FLOAT, view(name)));
}

std::string Settings::getString(const std::string& name)
{
	std::string value;
	es_settings_text(mValues, view(name), &value, Utils::RustText::append);
	return value;
}

bool Settings::setBool(const std::string& name, bool value)
{
	return set({ view(name), {}, value ? 1.0 : 0.0, ES_SETTING_BOOL });
}

bool Settings::setInt(const std::string& name, int value)
{
	return set({ view(name), {}, static_cast<double>(value), ES_SETTING_INT });
}

bool Settings::setFloat(const std::string& name, float value)
{
	return set({ view(name), {}, value, ES_SETTING_FLOAT });
}

bool Settings::setString(const std::string& name, const std::string& value)
{
	return set({ view(name), view(value), 0.0, ES_SETTING_TEXT });
}

SettingType Settings::getSettingType(const std::string& name)
{
	return static_cast<SettingType>(es_settings_kind(mValues, view(name)));
}

std::vector<std::string> Settings::getSettingsNames()
{
	std::vector<std::string> names;
	es_settings_names(mValues, false, &names, Utils::RustText::addItem);
	return names;
}

std::vector<std::string> Settings::getTextNames()
{
	std::vector<std::string> names;
	es_settings_names(mValues, true, &names, Utils::RustText::addItem);
	return names;
}
