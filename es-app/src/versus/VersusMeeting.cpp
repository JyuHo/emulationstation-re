#include "versus/VersusMeeting.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "versus/VersusGames.h"
#include "versus/VersusLobby.h"

#include <chrono>
#include <utility>

std::shared_ptr<VersusMatch> VersusMeeting::host(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, const std::string& relay, std::string& error)
{
	EsVersusPrints prints{};
	if (relay.empty() || !VersusGames::readPrints(*versus, game, prints))
	{
		error = _("THE MATCH CANNOT START.");
		return nullptr;
	}
	auto match = std::make_shared<VersusMatch>();
	match->versus = versus;
	match->nickname = VersusGames::hostName(code, prints);
	match->password = code.password;
	match->relay = relay;
	return match;
}

std::shared_ptr<VersusMatch> VersusMeeting::join(const std::shared_ptr<const Versus>& versus, const VersusCode& code, const VersusProgress& progress, std::string& error)
{
	constexpr auto patience = std::chrono::seconds(90);

	auto match = std::make_shared<VersusMatch>();
	match->versus = versus;
	match->nickname = VersusGames::playerName();
	match->password = code.password;

	const auto end = std::chrono::steady_clock::now() + patience;
	while (!match->room && std::chrono::steady_clock::now() < end && progress.pause(4000))
	{
		std::string reason;   // not there yet
		match->room = VersusLobby::findRoom(code, reason);
	}
	if (match->room && match->openBridge())
		return match;
	if (!progress.isCancelled())
		error = _("The other player did not start the match. Search again.");
	return nullptr;
}
