// Compares how the page of the NetPlay games reads the lobby and the local network, and its rows, with the C++ code they
// replaced (reference/OldNetplayLobby.cpp). Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_netplay.h"
#include "reference/OldNetplayLobby.h"
#include "utils/RustText.h"

#include <algorithm>
#include <arpa/inet.h>
#include <cstdio>
#include <iterator>
#include <random>

using Utils::RustText::text;
using Utils::RustText::view;

static_assert(sizeof(ad_packet) == ES_LOBBY_ANSWER_SIZE);

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::string upper(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](char c)
		    { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
		return text;
	}

	// The texts of a game, one after the other. An unknown checksum is empty now, and one of the lobby can have small letters
	std::string shown(const OldLobbyEntry& game)
	{
		const bool isRelayed = game.host_method == 3;
		const std::string crc = game.game_crc == "00000000" ? "" : upper(game.game_crc);
		return game.game_name + "|" + game.username + "|" + game.country + "|" + game.frontend + "|" + game.core_name + "|" + game.retroarch_version + "|" + crc + "|" +
		    (isRelayed ? game.mitm_ip : game.ip) + "|" + (isRelayed ? game.mitm_session : "") + "|" + std::to_string(isRelayed ? game.mitm_port : game.port) + "|" + (game.has_password ? "p" : "");
	}

	void addGame(void* games, const EsLobbyGame* game)
	{
		std::string line;
		for (const EsText part : { game->name, game->user, game->country, game->frontend, game->core, game->version, game->crc, game->ip, game->session })
			line += text(part) + "|";
		static_cast<std::vector<std::string>*>(games)->push_back(line + std::to_string(game->port) + "|" + (game->hasPassword ? "p" : "") + (game->hasWatchPassword ? "w" : ""));
	}

	std::string randomValue()
	{
		const char* values[] = { "null", "true", "false", "3", "0", "55435", "99999999999", "1.5", "\"\"", "\"00000000\"", "\"ab12CD34\"", "\"Snes9x\"", "\"192.0.2.1\"", "\"\\u00e9\\\"x\"", "[]", "{}" };
		return values[below(std::size(values))];
	}

	std::string randomLobby()
	{
		const char* names[] = { "username", "country", "game_name", "game_crc", "core_name", "ip", "port", "mitm_ip", "mitm_port", "mitm_session", "host_method", "has_password", "has_spectate_password", "retroarch_version", "frontend" };
		std::string json = "[";
		for (size_t count = below(5); count > 0; --count)
		{
			if (below(6) == 0)
			{
				json += randomValue() + ",";
				continue;
			}
			json += below(8) == 0 ? "{\"fields\":" + randomValue() + "}," : "{\"id\":1,\"fields\":{\"x\":1";
			if (json.back() == ',')
				continue;
			for (const std::string name : names)
				if (below(5) != 0)
					json += ",\"" + name + "\":" + (name == "host_method" && below(2) == 0 ? "3" : randomValue());
			json += "}},";
		}
		if (json.back() == ',')
			json.pop_back();
		return json + (below(30) == 0 ? "" : "]");
	}

	void compareLobby()
	{
		const std::string json = below(30) == 0 ? randomValue() : randomLobby();
		const bool onlyRelay = below(3) == 0;
		std::vector<OldLobbyEntry> entries;
		std::vector<std::string> expected;
		const bool isList = oldLobbyFromJson(json, onlyRelay, entries);
		for (const auto& entry : entries)
			expected.push_back(shown(entry) + (entry.has_spectate_password ? "w" : ""));

		std::vector<std::string> games;
		check(es_lobby_read(view(json), onlyRelay, &games, addGame) == isList, "is a list: " + json);
		check(games == expected, "games: " + json);
	}

	void compareAnswer()
	{
		ad_packet packet{};
		auto* bytes = reinterpret_cast<uint8_t*>(&packet);
		std::generate_n(bytes, sizeof(packet), []
		    { return below(12) == 0 ? 0 : static_cast<uint8_t>(' ' + below(90)); });
		packet.header = htonl(below(20) == 0 ? 0x52414E51 : 0x52414E53);
		packet.content_crc = below(4) == 0 ? 0 : static_cast<int32_t>(generator());
		packet.port = htonl(static_cast<uint32_t>(below(70000)));
		const uint32_t passwords = static_cast<uint32_t>(below(4));
		packet.has_password = htonl(passwords);

		OldLobbyEntry entry;
		std::vector<std::string> expected;
		if (oldLobbyFromLan(packet, "192.0.2.7", entry))
		{
			// one bit for each password: the old code gave both as soon as there was one
			entry.has_password = (passwords & 1) != 0;
			expected.push_back(shown(entry) + ((passwords & 2) != 0 ? "w" : ""));
		}
		std::vector<std::string> games;
		es_lobby_answer({ bytes, sizeof(packet) }, view("192.0.2.7"), &games, addGame);
		check(games == expected, "answer of the network");
	}

	void compareRows()
	{
		std::vector<OldLobbyEntry> games(below(12));
		std::vector<EsLobbyFound> found;
		for (auto& game : games)
		{
			game.place = static_cast<int>(found.size());
			game.isLan = below(4) == 0;
			game.hasFile = below(3) != 0;
			game.isCrcValid = game.hasFile && below(2) == 0;
			game.coreExists = game.hasFile && below(2) == 0;
			found.push_back({ game.isLan, game.hasFile, game.isCrcValid, game.coreExists });
		}
		const bool showsMissing = below(2) == 0;
		std::vector<std::string> rows;
		es_lobby_rows({ found.data(), found.size() }, showsMissing, &rows, [](void* rows, EsRowLabel group, size_t place)
		    { static_cast<std::vector<std::string>*>(rows)->push_back(group.text.length > 0 ? text(group.text) : "#" + std::to_string(place)); });
		check(rows == oldLobbyRows(games, showsMissing), "rows of the page");
	}
}

int main()
{
	for (int i = 0; i < 20000; ++i)
	{
		compareLobby();
		compareAnswer();
		compareRows();
	}
	printf("%s\n", failures == 0 ? "OK" : "FAILED");
	return failures == 0 ? 0 : 1;
}
