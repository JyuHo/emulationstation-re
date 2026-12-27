#include "SystemConf.h"
#include <algorithm>
#include "Log.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "Settings.h"
#include "Paths.h"

#include <string>

using Utils::RustText::view;

// Access to Batocera's system configuration file, with a fallback to
// es_settings.cfg when the platform does not provide one. Rust has the values of
// the file, and writes those that changed in one pass (rust/es-utils/src/config.rs).
// The file is readable only by the owner because it can store the
// RetroAchievements password.
static std::string mapSettingsName(const std::string& name)
{
	if (name == "system.language")
		return "Language";

	return name;
}

SystemConf* SystemConf::sInstance = NULL;   // NOLINT

SystemConf::SystemConf()
{
	const std::string file = Paths::getSystemConfFilePath();
	if (file.empty())
		return;

	bool isRead = false;
	mConfig = es_config_open(view(file), &isRead);
	if (!isRead)
		LOG(LogError) << "Unable to open " << file;
}

SystemConf* SystemConf::getInstance()
{
	if (sInstance == NULL)   // NOLINT
		sInstance = new SystemConf();

	return sInstance;
}

bool SystemConf::saveSystemConf()
{
	if (mConfig == nullptr)
		return Settings::getInstance()->saveFile();

	const EsSettingsSaved saved = es_config_save(mConfig);
	if (saved == ES_SETTINGS_FAILED)
		LOG(LogError) << "Unable to save " << Paths::getSystemConfFilePath();

	return saved == ES_SETTINGS_SAVED;
}

std::string SystemConf::get(const std::string& name)
{
	if (mConfig == nullptr)
		return Settings::getInstance()->getString(mapSettingsName(name));

	std::string value;
	es_config_get(mConfig, view(name), &value, Utils::RustText::append);
	return value;
}

std::vector<std::string> SystemConf::getKeysStartingWith(const std::string& prefix)
{
	std::vector<std::string> keys;
	if (mConfig != nullptr)
	{
		es_config_keys(mConfig, view(prefix), &keys, Utils::RustText::addItem);
		return keys;
	}

	// Without a configuration file of its own (the default), the values live in es_settings.cfg
	for (const auto& name : Settings::getInstance()->getSettingsNames())
		if (Utils::String::startsWith(name, prefix))
			keys.push_back(name);

	std::sort(keys.begin(), keys.end());
	keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
	return keys;
}

bool SystemConf::set(const std::string& name, const std::string& value)
{
	if (mConfig == nullptr)
		return Settings::getInstance()->setString(mapSettingsName(name), value == "auto" ? "" : value);

	return es_config_set(mConfig, view(name), view(value));
}

bool SystemConf::getBool(const std::string& name, bool defaultValue)
{
	if (mConfig == nullptr)
		return Settings::getInstance()->getBool(mapSettingsName(name));

	if (defaultValue)
		return get(name) != "0";

	return get(name) == "1";
}

bool SystemConf::setBool(const std::string& name, bool value)
{
	if (mConfig == nullptr)
		return Settings::getInstance()->setBool(mapSettingsName(name), value);

	return set(name, value ? "1" : "0");
}

bool SystemConf::getIncrementalSaveStates()
{
	auto valGSS = SystemConf::getInstance()->get("global.incrementalsavestates");
	return valGSS != "0" && valGSS != "2";
}

bool SystemConf::getIncrementalSaveStatesUseCurrentSlot()
{
	return SystemConf::getInstance()->get("global.incrementalsavestates") == "2";
}
