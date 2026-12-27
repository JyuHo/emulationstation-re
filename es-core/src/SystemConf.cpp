#include "SystemConf.h"
#include <algorithm>
#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "Settings.h"
#include "Paths.h"

#include <set>
#include <string>

// Access to Batocera's system configuration file, with a fallback to
// es_settings.cfg when the platform does not provide one. Writes are collected
// in changedConf and written in one pass by saveSystemConf(), in Rust
// (rust/es-utils/src/config.rs). The file is readable only by the owner because
// it can store the RetroAchievements password.
static std::string mapSettingsName(const std::string& name)
{
	if (name == "system.language")
		return "Language";

	return name;
}

SystemConf* SystemConf::sInstance = NULL;   // NOLINT

// NOLINTNEXTLINE
static std::map<std::string, std::string> defaults = {
	{ "kodi.enabled", "1" },
	{ "kodi.atstartup", "0" },
	{ "audio.bgmusic", "1" },
	{ "wifi.enabled", "0" },
	{ "system.hostname", "emulationstation" },
	{ "global.retroachievements", "0" },
	{ "global.retroachievements.hardcore", "0" },
	{ "global.retroachievements.leaderboards", "0" },
	{ "global.retroachievements.verbose", "0" },
	{ "global.retroachievements.screenshot", "0" },
	{ "global.retroachievements.username", "" },
	{ "global.retroachievements.password", "" },
	{ "global.netplay_public_announce", "1" },
	{ "global.ai_service_enabled", "0" },
};

SystemConf::SystemConf()
{
	mSystemConfFile = Paths::getSystemConfFilePath();
	if (mSystemConfFile.empty())
		return;

	loadSystemConf();
}

SystemConf* SystemConf::getInstance()
{
	if (sInstance == NULL)   // NOLINT
		sInstance = new SystemConf();

	return sInstance;
}

bool SystemConf::loadSystemConf()
{
	if (mSystemConfFile.empty())
		return true;

	changedConf.clear();

	const bool loaded = es_config_read(Utils::RustText::view(mSystemConfFile), &confMap, [](void* out, EsText key, EsText value)
	    { (*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(key)] = Utils::RustText::text(value); });
	if (!loaded)
		LOG(LogError) << "Unable to open " << mSystemConfFile;

	return loaded;
}

bool SystemConf::saveSystemConf()
{
	if (mSystemConfFile.empty())
		return Settings::getInstance()->saveFile();

	// Nothing was set since the last save, so leave the file untouched.
	if (changedConf.empty())
		return false;

	std::vector<EsConfigValue> changes;
	for (const auto& name : changedConf)
		changes.push_back({ Utils::RustText::view(name), Utils::RustText::view(confMap[name]) });

	if (!es_config_save(Utils::RustText::view(mSystemConfFile), changes.data(), changes.size()))
	{
		LOG(LogError) << "Unable to save " << mSystemConfFile;
		return false;
	}

	changedConf.clear();

	return true;
}

std::string SystemConf::get(const std::string& name)
{
	if (mSystemConfFile.empty())
		return Settings::getInstance()->getString(mapSettingsName(name));

	auto it = confMap.find(name);
	if (it != confMap.cend())
		return it->second;

	auto dit = defaults.find(name);
	if (dit != defaults.cend())
		return dit->second;

	return "";
}

std::vector<std::string> SystemConf::getKeysStartingWith(const std::string& prefix)
{
	std::vector<std::string> keys;

	// Without a configuration file of its own (the default), the values live in es_settings.cfg
	if (mSystemConfFile.empty())
	{
		for (const auto& name : Settings::getInstance()->getSettingsNames())
			if (Utils::String::startsWith(name, prefix))
				keys.push_back(name);

		std::sort(keys.begin(), keys.end());
		keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
		return keys;
	}

	for (auto it = confMap.lower_bound(prefix); it != confMap.cend() && Utils::String::startsWith(it->first, prefix); ++it)
		keys.push_back(it->first);

	return keys;
}

bool SystemConf::set(const std::string& name, const std::string& value)
{
	if (mSystemConfFile.empty())
		return Settings::getInstance()->setString(mapSettingsName(name), value == "auto" ? "" : value);

	if (confMap.count(name) == 0 || confMap[name] != value)
	{
		confMap[name] = value;
		changedConf.insert(name);
		return true;
	}

	return false;
}

bool SystemConf::getBool(const std::string& name, bool defaultValue)
{
	if (mSystemConfFile.empty())
		return Settings::getInstance()->getBool(mapSettingsName(name));

	if (defaultValue)
		return get(name) != "0";

	return get(name) == "1";
}

bool SystemConf::setBool(const std::string& name, bool value)
{
	if (mSystemConfFile.empty())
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
