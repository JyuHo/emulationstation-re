#include "versus/VersusGames.h"

#include "FileData.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "online/OnlineAvatar.h"
#include "online/OnlineKey.h"
#include "online/OnlineProfile.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "versus/VersusProgram.h"

using Utils::RustText::view;

bool VersusGames::readPrints(const Versus& versus, FileData* game, EsVersusPrints& prints)
{
	const std::string core = VersusProgram::find(versus);
	const std::string path = game->getPath();
	return !core.empty() && es_versus_prints(view(path), view(core), &prints);
}

std::string VersusGames::playerName()
{
	const auto profile = OnlineProfile::load();
	return profile ? profile->name : Utils::String::trim(SystemConf::getInstance()->get("global.netplay.nickname"));
}

std::string VersusGames::hostName(const VersusCode& code, const EsVersusPrints& prints)
{
	std::string name;
	const std::string player = playerName();
	es_versus_host_name(view(player), view(code.text), prints, &name, Utils::RustText::append);
	return name;
}

std::string VersusGames::searchRequest(const Versus& versus, FileData* game, const std::vector<EsVersusRelay>& relays)
{
	const std::string core = VersusProgram::find(versus);
	const std::string path = game->getPath();
	const std::string name = playerName();
	const auto profile = OnlineProfile::load();
	const std::string key = profile ? OnlineKey::own() : "";
	const std::string avatar = profile ? OnlineAvatar::name(profile->avatar) : "";
	const EsVersusPlayer player = { view(name), view(key), view(avatar), static_cast<uint8_t>(profile ? profile->color : 0) };
	std::string request;
	if (!core.empty())
		es_versus_search(versus.get(), &player, view(path), view(core), relays.data(), relays.size(), &request, Utils::RustText::append);
	return request;
}
