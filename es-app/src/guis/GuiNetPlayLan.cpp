// Discovery of the netplay games on the local network: a broadcast query is sent when the screen
// opens, and every answer that matches a local game is added to the LAN list. The list is rebuilt
// when a new answer arrives.
#include "guis/GuiNetPlay.h"

#include "FileData.h"

#include <arpa/inet.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

bool GuiNetPlay::populateFromLan()
{
	if (mLanLobbySocket < 0)
		return false;

	bool changed = false;

	struct sockaddr_in serverAddr;
	socklen_t addrLen = sizeof(serverAddr);
	ad_packet response;

	while (true)
	{
		ssize_t received = recvfrom(mLanLobbySocket, &response, sizeof(response), 0, (struct sockaddr*)&serverAddr, &addrLen);
		if (received < 0)
			break;

		if (received != sizeof(response))
			continue;

		if (ntohl(response.header) != DISCOVERY_RESPONSE_MAGIC)
			continue;

		LobbyAppEntry game = {};

		game.isCrcValid = false;
		game.core_name = response.core;

		char crcBuf[9];
		snprintf(crcBuf, sizeof(crcBuf), "%08X", ntohl(response.content_crc));
		game.game_crc = std::string(crcBuf);

		const bool isCrcKnown = game.game_crc != "00000000";
		FileData* file = isCrcKnown ? getFileData(game.game_crc, true, game.core_name) : nullptr;
		if (file == nullptr)
		{
			file = getFileData(response.content, false, game.core_name);
			if (file != nullptr)
				file->checkCrc32();
		}

		game.fileData = file;
		game.username = response.nick;

		if (file != nullptr)
		{
			std::string fileCRC = file->getMetadata(MetaDataId::Crc32);
			if (isCrcKnown && game.game_crc == fileCRC)
				game.isCrcValid = true;
		}

		game.subsystem_name = response.subsystem_name;
		game.frontend = response.frontend;
		game.ip = inet_ntoa(serverAddr.sin_addr);
		game.country = "lan";
		game.has_password = (ntohl(response.has_password) & 1) != 0;
		game.has_spectate_password = (ntohl(response.has_password) & 2) != 0;
		game.game_name = response.content;
		game.retroarch_version = response.retroarch_version;
		game.core_version = response.core_version;
		game.port = ntohl(response.port);

		game.coreExists = coreExists(file, game.core_name);

		if (!std::any_of(mLanEntries.cbegin(), mLanEntries.cend(), [game](const LobbyAppEntry& entry)
		        { return entry.country == "lan" && entry.ip == game.ip && entry.port == game.port && entry.username == game.username && entry.game_crc == game.game_crc; }))
		{
			mLanEntries.push_back(std::move(game));
			changed = true;
		}
	}

	// else they are shown with those of the lobby
	if (changed && mLobbyRequest == nullptr)
		refreshList();

	return true;
}
