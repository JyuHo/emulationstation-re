#include "online/ServiceState.h"

#include "SystemConf.h"
#include "challenges/Challenges.h"
#include "es_rust_online_pages.h"
#include "guis/SettingsRow.h"
#include "online/OnlineProfile.h"
#include "romm/RommConfig.h"
#include "utils/RustText.h"

using Utils::RustText::view;

namespace
{
	void appendServiceText(void* out, EsRowLabel piece)
	{
		static_cast<std::string*>(out)->append(settingsRowText(piece));
	}
}   // namespace

std::string ServiceState::online()
{
	const auto profile = OnlineProfile::load();
	const std::string name = profile ? profile->name : "";
	const std::string friendCode = profile ? profile->friendCode : "";
	std::string text;
	es_online_service_online(profile.has_value(), view(name), view(friendCode), &text, appendServiceText);
	return text;
}

std::string ServiceState::challenges()
{
	const std::string url = SystemConf::getInstance()->get(Challenges::CONF_URL);
	std::string text;
	es_online_service_challenges(view(url), &text, appendServiceText);
	return text;
}

std::string ServiceState::achievements()
{
	const std::string player = SystemConf::getInstance()->get("global.retroachievements.username");
	std::string text;
	es_online_service_achievements(view(player), SystemConf::getInstance()->getBool("global.retroachievements"), &text, appendServiceText);
	return text;
}

std::string ServiceState::netplay()
{
	std::string text;
	es_online_service_netplay(SystemConf::getInstance()->getBool("global.netplay"), &text, appendServiceText);
	return text;
}

std::string ServiceState::romm()
{
	const auto config = Romm::RommConfig::load();
	std::string text;
	es_online_service_romm(view(config.url), config.enabled, config.isPaired(), view(config.username), &text, appendServiceText);
	return text;
}
