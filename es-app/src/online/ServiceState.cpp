#include "online/ServiceState.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "challenges/Challenges.h"
#include "guis/GuiRommSettingsText.h"
#include "online/OnlineProfile.h"
#include "romm/RommConfig.h"
#include "utils/StringUtil.h"

namespace
{
	std::string conf(const char* name)
	{
		return Utils::String::trim(SystemConf::getInstance()->get(name));
	}

	// "scores.example.org" for "https://scores.example.org/es"
	std::string host(const std::string& url)
	{
		const size_t scheme = url.find("://");
		const std::string rest = scheme == std::string::npos ? url : url.substr(scheme + 3);
		return rest.substr(0, rest.find('/'));
	}
}   // namespace

std::string ServiceState::online()
{
	const auto profile = OnlineProfile::load();
	return profile ? profile->name + " · " + profile->friendCode : _("NOT CONFIGURED");
}

std::string ServiceState::challenges()
{
	const std::string server = host(conf(Challenges::CONF_URL));
	return server.empty() ? _("NOT CONFIGURED") : server;
}

std::string ServiceState::achievements()
{
	const std::string player = conf("global.retroachievements.username");
	if (player.empty())
		return _("NOT CONFIGURED");
	return SystemConf::getInstance()->getBool("global.retroachievements") ? player : _("DISABLED");
}

std::string ServiceState::netplay()
{
	return SystemConf::getInstance()->getBool("global.netplay") ? _("ENABLED") : _("DISABLED");
}

std::string ServiceState::romm()
{
	const auto config = Romm::RommConfig::load();
	if (config.url.empty())
		return _("NOT CONFIGURED");
	return config.enabled ? rommAccountText(config) : _("DISABLED");
}
