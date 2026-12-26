#include "LaunchLock.h"

#include "FileData.h"
#include "challenges/Challenge.h"
#include "versus/VersusMatch.h"

namespace launcher = es::launcher;

launcher::Netplay LaunchLock::readMatch(const VersusMatch& match)
{
	launcher::Netplay netplay;
	netplay.mode = match.isHost() ? launcher::Netplay::Mode::Host : launcher::Netplay::Mode::Client;
	netplay.password = match.password;
	netplay.nickname = match.nickname;
	netplay.announce = match.announce;
	netplay.relay = match.relay;
	netplay.ping = match.ping;
	if (match.tunnel != nullptr)
		netplay.port = match.bridgePort;
	if (match.room)
	{
		netplay.host = "127.0.0.1";
		netplay.port = match.bridgePort;
		netplay.password.clear();   // the bridge gives it
		netplay.session = match.room->session;
	}
	return netplay;
}

std::optional<launcher::Challenge> LaunchLock::read(const LaunchGameOptions& options)
{
	if (options.versus != nullptr)
		return launcher::Challenge{ ChallengeSession::freePort(), {}, "versus" };
	if (options.challenge != nullptr)
		return launcher::Challenge{ ChallengeSession::freePort(), options.challenge->coreOptions() };
	return std::nullopt;
}
