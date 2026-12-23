#include "versus/VersusLobby.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "SystemConf.h"

#include <chrono>
#include <thread>

namespace
{
	// Asks the lobby of RetroArch. In HTTP, as RetroArch itself: the lobby does not always answer in HTTPS. What it says is
	// public, and nothing secret is sent. Empty when it does not answer.
	std::string askLobby(const std::string& url, std::string& error)
	{
		constexpr auto patience = std::chrono::seconds(15);

		HttpReq request(url);
		const auto end = std::chrono::steady_clock::now() + patience;
		while (request.status() == HttpReq::REQ_IN_PROGRESS && std::chrono::steady_clock::now() < end)
			std::this_thread::sleep_for(std::chrono::milliseconds(5));

		if (request.status() == HttpReq::REQ_SUCCESS)
			return request.getContent();

		error = _("The public list of RetroArch does not answer. Try again later, or play on the same network.");
		LOG(LogWarning) << "Versus: " << url << ": " << request.getErrorMsg();
		return "";
	}

	std::string readLobby(std::string& error)
	{
		const std::string url = SystemConf::getInstance()->get("global.netplay.lobby");
		return askLobby(url.empty() ? "http://lobby.libretro.com/list/" : url, error);
	}
}   // namespace

std::optional<VersusRoom> VersusLobby::findRoom(const VersusCode& code, std::string& error)
{
	if (auto room = VersusRoom::findNear(code))
		return room;

	const std::string lobby = readLobby(error);
	if (lobby.empty())
		return std::nullopt;

	bool isReadable = false;
	auto room = VersusRoom::findInLobby(lobby, code, isReadable);
	if (!isReadable)
		error = _("The list of the matches cannot be read");
	else if (!room)
		error = _("There is no match with this code. Your friend must start the game first, then wait a few seconds.");
	return room;
}

std::optional<std::string> VersusLobby::findRelay(std::string& error)
{
	const std::string name = SystemConf::getInstance()->get("global.netplay.relay");
	if (name.empty() || name == "none")
		return "";
	if (name == "custom")
		return SystemConf::getInstance()->get("global.netplay.customserver");

	const std::string answer = askLobby("http://lobby.libretro.com/tunnel?name=" + HttpReq::urlEncode(name), error);
	if (answer.empty())
		return std::nullopt;
	std::string relay = readVersusRelay(answer);
	if (!relay.empty())
		return relay;
	error = _("This relay does not answer. Choose another one:") + " " + name;
	return std::nullopt;
}
