// The NetPlay games of the local network: a question is sent to all its computers, and those that wait for players answer.
#include "guis/GuiNetPlay.h"

#include "SystemConf.h"
#include "utils/RustText.h"
#include "utils/Sockets.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <array>

// from RetroArch network/netplay
static constexpr uint32_t DISCOVERY_QUERY_MAGIC = 0x52414E51;   // RANQ
static constexpr int NETPLAY_PORT = 55435;

void GuiNetPlay::askLan()
{
	mLanTime = 0;

	if (mLanSocket < 0)
	{
		mLanSocket = Sockets::openBroadcast();
		if (mLanSocket < 0)
			return;
	}

	const int port = Utils::String::toInteger(SystemConf::getInstance()->get("global.netplay.port"));
	sockaddr_in everyone = {};
	everyone.sin_family = AF_INET;
	everyone.sin_port = htons(port > 0 ? port : NETPLAY_PORT);
	everyone.sin_addr.s_addr = htonl(INADDR_BROADCAST);

	const uint32_t question = htonl(DISCOVERY_QUERY_MAGIC);
	sendto(mLanSocket, reinterpret_cast<const char*>(&question), sizeof(question), 0, reinterpret_cast<sockaddr*>(&everyone), sizeof(everyone));
}

static bool isSame(const NetPlayGame& a, const NetPlayGame& b)
{
	return a.found.isLan && b.found.isLan && a.ip == b.ip && a.port == b.port && a.user == b.user && a.crc == b.crc;
}

void GuiNetPlay::readLan()
{
	if (mLanSocket < 0)
		return;

	bool isNew = false;
	std::array<uint8_t, ES_LOBBY_ANSWER_SIZE + 1> packet{};   // a longer one is not an answer
	sockaddr_in sender = {};
	while (true)
	{
		socklen_t length = sizeof(sender);
		const ssize_t received = recvfrom(mLanSocket, reinterpret_cast<char*>(packet.data()), packet.size(), 0, reinterpret_cast<sockaddr*>(&sender), &length);
		if (received < 0)
			break;

		std::vector<NetPlayGame> found;
		const std::string ip = inet_ntoa(sender.sin_addr);
		es_lobby_answer({ packet.data(), static_cast<size_t>(received) }, Utils::RustText::view(ip), &found, [](void* found, const EsLobbyGame* game)
		    { static_cast<std::vector<NetPlayGame>*>(found)->emplace_back(*game, true); });

		for (const auto& game : found)
			if (std::none_of(mGames.cbegin(), mGames.cend(), [&game](const NetPlayGame& known)
			        { return isSame(game, known); }))
			{
				mGames.push_back(game);
				isNew = true;
			}
	}

	// else the page shows them with those of the lobby
	if (isNew && mLobbyRequest == nullptr)
		showGames();
}
