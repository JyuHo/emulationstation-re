#include "versus/VersusRelays.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/VersusLobby.h"
#include "versus/VersusMatch.h"

namespace
{
	std::string askRelay(const std::string& name, std::string& error)
	{
		return readVersusRelay(VersusLobby::ask("http://lobby.libretro.com/tunnel?name=" + HttpReq::urlEncode(name), error));
	}
}   // namespace

std::optional<std::string> VersusRelays::findChosen(std::string& error)
{
	const std::string name = SystemConf::getInstance()->get("global.netplay.relay");
	if (name.empty() || name == "none")
		return "";
	if (name == "custom")
		return SystemConf::getInstance()->get("global.netplay.customserver");

	std::string relay = askRelay(name, error);
	if (!relay.empty())
		return relay;
	if (error.empty())
		error = _("This relay does not answer. Choose another one:") + " " + name;
	return std::nullopt;
}

std::map<std::string, std::string> VersusRelays::findAll(std::string& error)
{
	std::map<std::string, std::string> relays;
	for (const std::string name : { "madrid", "nyc", "saopaulo", "singapore" })
	{
		const std::string relay = askRelay(name, error);
		if (!relay.empty())
			relays.emplace(name, relay);
		if (!error.empty())
			break;
	}
	return relays;
}

std::vector<EsVersusRelay> VersusRelays::measure(const std::map<std::string, std::string>& relays)
{
	std::vector<EsVersusRelay> measured;
	measured.reserve(relays.size());
	for (const auto& [name, place] : relays)
		measured.push_back({ Utils::RustText::view(name), Utils::RustText::view(place), 0 });
	es_versus_measure(measured.data(), measured.size());

	std::erase_if(measured, [](const auto& relay)
	    { return relay.ping == 0; });
	return measured;
}
