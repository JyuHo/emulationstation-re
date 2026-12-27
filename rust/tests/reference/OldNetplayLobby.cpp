#include "reference/OldNetplayLobby.h"

#include "utils/JsonDocument.h"
#include "utils/JsonLoose.h"

#include <algorithm>
#include <arpa/inet.h>
#include <cstdio>

bool oldLobbyFromJson(const std::string& json, bool onlyRelay, std::vector<OldLobbyEntry>& entries)
{
	Utils::Json::Document doc;
	if (!doc.parse(json) || !doc.root().isArray())
		return false;

	for (const Utils::Json::Value& item : doc.root().children())
	{
		const Utils::Json::Value fields = item["fields"];
		if (!fields.isObject())
			continue;

		OldLobbyEntry game;
		game.host_method = Utils::Json::smallInteger(fields["host_method"]);
		if (onlyRelay && game.host_method != 3)
			continue;

		game.core_name = fields["core_name"].text();
		game.username = fields["username"].text();
		game.game_crc = fields["game_crc"].text();
		game.mitm_ip = fields["mitm_ip"].text();
		game.frontend = fields["frontend"].text();
		game.ip = fields["ip"].text();
		game.country = fields["country"].text();
		game.has_password = fields["has_password"].boolean();
		game.game_name = fields["game_name"].text();
		game.has_spectate_password = fields["has_spectate_password"].boolean();
		game.mitm_port = Utils::Json::smallInteger(fields["mitm_port"]);
		game.mitm_session = fields["mitm_session"].text();
		game.retroarch_version = fields["retroarch_version"].text();
		game.port = Utils::Json::smallInteger(fields["port"]);
		entries.push_back(game);
	}
	return true;
}

// The texts are cut at their size here: the old code read what followed one without a zero
template <size_t Size>
static std::string field(const char (&text)[Size])
{
	return std::string(text, std::find(text, text + Size, 0));
}

bool oldLobbyFromLan(const ad_packet& response, const std::string& ip, OldLobbyEntry& game)
{
	if (ntohl(response.header) != 0x52414E53)
		return false;

	game.core_name = field(response.core);
	char crcBuf[9];
	snprintf(crcBuf, sizeof(crcBuf), "%08X", ntohl(response.content_crc));
	game.game_crc = std::string(crcBuf);
	game.username = field(response.nick);
	game.frontend = field(response.frontend);
	game.ip = ip;
	game.country = "lan";
	game.has_password = ntohl(response.has_password);
	game.game_name = field(response.content);
	game.retroarch_version = field(response.retroarch_version);
	game.port = ntohl(response.port);
	return true;
}

std::vector<std::string> oldLobbyRows(const std::vector<OldLobbyEntry>& games, bool netPlayShowMissingGames)
{
	std::vector<std::string> rows;
	const auto add = [&rows](const OldLobbyEntry& game)
	{ rows.push_back("#" + std::to_string(game.place)); };

	std::vector<OldLobbyEntry> lan;
	std::vector<OldLobbyEntry> lobby;
	for (const auto& game : games)
		(game.isLan ? lan : lobby).push_back(game);
	std::stable_sort(lobby.begin(), lobby.end(), [](const OldLobbyEntry& a, const OldLobbyEntry& b)
	    { return a.isCrcValid != b.isCrcValid ? a.isCrcValid : a.coreExists && !b.coreExists; });

	// The name of the group was also there when none of these games was here
	if (std::any_of(lan.cbegin(), lan.cend(), [](const OldLobbyEntry& game)
	        { return game.hasFile; }))
		rows.push_back("LAN GAMES");
	for (const auto& game : lan)
		if (game.hasFile)
			add(game);

	bool groupAvailable = false;
	for (const auto& game : lobby)
	{
		if (!game.hasFile)
			continue;
		if (!netPlayShowMissingGames && !game.coreExists)
			continue;
		if (!groupAvailable)
		{
			rows.push_back(netPlayShowMissingGames ? "AVAILABLE GAMES" : "ONLINE GAMES");
			groupAvailable = true;
		}
		add(game);
	}

	if (netPlayShowMissingGames)
	{
		bool groupUnavailable = false;
		for (const auto& game : lobby)
		{
			if (game.hasFile)
				continue;
			if (!groupUnavailable)
			{
				rows.push_back("UNAVAILABLE GAMES");
				groupUnavailable = true;
			}
			add(game);
		}
	}
	return rows;
}
