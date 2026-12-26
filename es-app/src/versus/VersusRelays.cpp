#include "versus/VersusRelays.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/VersusMatch.h"

#include <chrono>
#include <thread>

namespace
{
	// In HTTP, as RetroArch itself: the lobby does not always answer in HTTPS. What it says is public, and nothing secret is
	// sent. Empty when it does not answer.
	std::string askRelay(const std::string& name, std::string& error)
	{
		constexpr auto patience = std::chrono::seconds(15);

		HttpReq request("http://lobby.libretro.com/tunnel?name=" + HttpReq::urlEncode(name));
		const auto end = std::chrono::steady_clock::now() + patience;
		while (request.status() == HttpReq::REQ_IN_PROGRESS && std::chrono::steady_clock::now() < end)
			std::this_thread::sleep_for(std::chrono::milliseconds(5));

		if (request.status() == HttpReq::REQ_SUCCESS)
			return readVersusRelay(request.getContent());
		error = _("The quality of your connection cannot be measured. Try again later, or play with a friend.");
		LOG(LogWarning) << "Versus: relay " << name << ": " << request.getErrorMsg();
		return "";
	}
}   // namespace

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
