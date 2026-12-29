// Compares the page of NetPlay in Rust with the C++ code it replaced: GuiNetPlayEntry.cpp, GuiNetPlayList.cpp and
// GuiNetPlaySettings.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_netplay_page.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <limits>
#include <pugixml/src/pugixml.hpp>
#include <random>
#include <string>
#include <utility>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::string randomText(const std::vector<std::string>& pieces, int longest)
	{
		std::string result;
		for (int left = below(longest); left > 0; --left)
			result += pieces[static_cast<size_t>(below(static_cast<int>(pieces.size())))];
		return result;
	}

	std::string upper(std::string value)
	{
		value.resize(es_text_upper(reinterpret_cast<uint8_t*>(value.data()), value.size()));
		return value;
	}

	struct Pieces
	{
		std::string text;
		std::vector<std::string> translated;
		std::vector<std::pair<std::string, bool>> all;
	};

	void appendPiece(void* out, EsRowLabel piece)
	{
		auto& result = *static_cast<Pieces*>(out);
		const std::string words = text(piece.text);
		result.text += words;
		result.all.emplace_back(words, piece.isTranslated);
		if (piece.isTranslated)
			result.translated.push_back(words);
	}

	void compareEntry()
	{
		static const std::vector<std::string> pieces = { "a", "é", " ", "Snes9x", "1.19", "AB12", "" };
		const std::string core = randomText(pieces, 3), version = randomText(pieces, 3), crc = randomText(pieces, 3);
		const bool hasFile = below(2) != 0;
		EsLobbyFound found = { below(3) == 0, below(2) != 0, below(2) != 0, below(2) != 0 };
		if (!hasFile)
			found.isHere = false;

		std::string expected = "\xEF\x84\x9B  " + core + " (" + version + ")";
		std::vector<std::string> expectedTranslated;
		if (hasFile)
		{
			EsText sign{};
			const EsRowLabel status = es_lobby_file(found, view(crc), &sign);
			expected += (found.isSameFile ? "  " : "   ") + text(sign) + "  " + text(status.text);
			expectedTranslated.push_back(text(status.text));
			if (!found.hasCore)
			{
				expected += "   \xEF\x81\xB1  UNAVAILABLE CORE";
				expectedTranslated.push_back("UNAVAILABLE CORE");
			}
		}

		Pieces details;
		es_netplay_entry_details(view(core), view(version), hasFile, found, view(crc), &details, appendPiece);
		check(details.text == expected, "the details of a game: " + expected);
		check(details.translated == expectedTranslated, "the translated texts of the details");

		const std::string user = randomText(pieces, 3), country = randomText(pieces, 3), frontend = randomText(pieces, 3);
		Pieces info;
		es_netplay_entry_user(view(user), view(country), view(frontend), &info, appendPiece);
		check(info.text == "\xEF\x80\x87  " + user + "  \xEF\x82\xAC  " + country + "  \xEF\x84\x88  " + frontend, "the user of a game");
		check(info.translated.empty(), "the user of a game is not translated");

		const bool hasPassword = below(2) != 0, hasWatchPassword = below(2) != 0;
		const std::string expectedLock = !(hasPassword || hasWatchPassword) ? "" : (hasWatchPassword ? "\xEF\x80\xA3" : "\xEF\x81\xAE");
		check(text(es_netplay_lock_sign(hasPassword, hasWatchPassword)) == expectedLock, "the sign of a game with a password");
	}

	std::vector<std::pair<std::string, std::string>> oldRelayServers(const std::string& xml)
	{
		std::vector<std::pair<std::string, std::string>> result;
		pugi::xml_document document;
		if (!document.load_buffer(xml.data(), xml.size()))
			return result;
		const pugi::xml_node root = document.child("community_relay_servers");
		if (!root)
			return result;
		for (const pugi::xml_node server : root.children("server"))
		{
			if (!server.attribute("id"))
				continue;
			const std::string id = server.attribute("id").value();
			if (id.empty())
				continue;
			if (!server.attribute("address"))
				continue;
			const std::string address = server.attribute("address").value();
			if (address.empty())
				continue;
			result.emplace_back(id, address);
		}
		return result;
	}

	void compareRelayServers()
	{
		static const std::vector<std::string> ids = { "paris", "osaka", "a&b", "é", "" };
		static const std::vector<std::string> addresses = { "1.2.3.4", "host:55435", "&lt;", "" };
		std::string xml = below(4) == 0 ? "" : "<?xml version=\"1.0\"?>\n<community_relay_servers>\n";
		for (int count = below(6); count > 0 && !xml.empty(); --count)
		{
			xml += "  <server";
			if (below(4) != 0)
				xml += " id=\"" + ids[static_cast<size_t>(below(static_cast<int>(ids.size())))] + "\"";
			if (below(4) != 0)
				xml += " address=\"" + addresses[static_cast<size_t>(below(static_cast<int>(addresses.size())))] + "\"";
			xml += " />\n";
		}
		if (!xml.empty())
			xml += "</community_relay_servers>\n";
		if (below(20) == 0)
			xml = "<other/>";

		const auto expected = oldRelayServers(xml);
		std::vector<std::pair<std::string, std::string>> found;
		es_netplay_relay_servers(view(xml), &found, [](void* out, EsText id, EsText address)
		    { static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(text(id), text(address)); });
		check(found == expected, "relay servers: " + xml);
	}

	void compareRelayMenu()
	{
		std::vector<std::pair<std::string, std::string>> servers;
		for (int count = below(5); count > 0; --count)
			servers.emplace_back(static_cast<char>('a' + below(4)) + std::to_string(below(8)), "addr" + std::to_string(below(3)));
		std::vector<EsNetplayRelayServer> views;
		for (const auto& [id, address] : servers)
			views.push_back({ view(id), view(address) });

		static const char* const selectedValues[] = { "", "nyc", "madrid", "montreal", "saopaulo", "custom", "unknown", "addr0" };
		const std::string selected = selectedValues[below(static_cast<int>(std::size(selectedValues)))];
		const std::string customAddress = "addr" + std::to_string(below(3));

		std::string resolved = selected;
		if (selected == "custom")
			for (const auto& [id, address] : servers)
				if (address == customAddress)
				{
					resolved = id;
					break;
				}

		struct Choice
		{
			std::string label, value;
			bool selected;
		};
		std::vector<Choice> expected = {
			{ "NONE", "", resolved.empty() },
			{ "NEW YORK", "nyc", resolved == "nyc" },
			{ "MADRID", "madrid", resolved == "madrid" },
			{ "MONTREAL", "montreal", resolved == "montreal" },
			{ "SAO PAULO", "saopaulo", resolved == "saopaulo" },
		};
		for (const auto& [id, address] : servers)
			expected.push_back({ upper(id), id, resolved == id });
		expected.push_back({ "CUSTOM", "custom", resolved == "custom" });
		if (std::ranges::none_of(expected, [](const Choice& choice)
		        { return choice.selected; }))
			expected.front().selected = true;
		const bool expectedShowsCustom = resolved == "custom" && std::ranges::none_of(servers, [&](const auto& server)
		                                                             { return server.second == customAddress; });

		std::vector<Choice> found;
		const bool showsCustom = es_netplay_relay_menu(view(selected), views.data(), views.size(), view(customAddress), &found, [](void* out, const EsNetplayRelayChoice* choice)
		    { static_cast<std::vector<Choice>*>(out)->push_back({ text(choice->label.text), text(choice->value), choice->selected }); });
		bool same = found.size() == expected.size();
		for (size_t i = 0; same && i < found.size(); ++i)
			same = found[i].label == expected[i].label && found[i].value == expected[i].value && found[i].selected == expected[i].selected;
		check(same, "relay menu: " + selected + " " + customAddress);
		check(showsCustom == expectedShowsCustom, "custom relay address shown");
	}

	void compareRelayChange()
	{
		std::vector<std::pair<std::string, std::string>> servers;
		for (int count = below(4); count > 0; --count)
			servers.emplace_back("id" + std::to_string(below(4)), "addr" + std::to_string(below(4)));
		std::vector<EsNetplayRelayServer> views;
		for (const auto& [id, address] : servers)
			views.push_back({ view(id), view(address) });

		const std::string newRelay = std::string(below(2) ? "id" : "x") + std::to_string(below(5));
		const std::string original = below(2) ? "addr" + std::to_string(below(4)) : "";
		const std::string backup = below(2) ? "back" + std::to_string(below(4)) : "";

		std::vector<std::pair<std::string, std::string>> expected;
		auto it = std::ranges::find(servers, newRelay, &std::pair<std::string, std::string>::first);
		if (it != servers.cend())
		{
			expected.emplace_back("global.netplay.relay", "custom");
			expected.emplace_back("global.netplay.customserver", it->second);
			const bool foundOriginal = std::ranges::any_of(servers, [&](const auto& server)
			    { return server.second == original; });
			if (!foundOriginal)
				expected.emplace_back("global.netplay.customserver.backup", original);
		}
		else if (newRelay == "custom")
		{
			expected.emplace_back("global.netplay.relay", newRelay);
			if (!backup.empty())
				expected.emplace_back("global.netplay.customserver", backup);
			else if (std::ranges::any_of(servers, [&](const auto& server)
			             { return server.second == original; }))
				expected.emplace_back("global.netplay.customserver", "");
		}
		else
			expected.emplace_back("global.netplay.relay", newRelay);

		std::vector<std::pair<std::string, std::string>> found;
		es_netplay_relay_change(view(newRelay), view(original), view(backup), views.data(), views.size(), &found, [](void* out, EsText key, EsText value)
		    { static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(text(key), text(value)); });
		check(found == expected, "relay change: " + newRelay);
	}

	void compareCursor()
	{
		const size_t group = std::numeric_limits<size_t>::max();
		std::vector<size_t> shown;
		for (int count = below(10); count > 0; --count)
			shown.push_back(below(4) == 0 ? group : static_cast<size_t>(below(8)));
		const size_t selected = below(3) == 0 ? group : static_cast<size_t>(below(8));

		size_t expected = 0;
		if (selected != group)
		{
			const auto row = std::ranges::find(shown, selected);
			if (row != shown.cend())
				expected = static_cast<size_t>(row - shown.cbegin());
		}
		check(es_netplay_cursor_after(shown.data(), shown.size(), selected) == expected, "cursor after rebuilding");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 50000; ++i)
	{
		compareEntry();
		compareRelayServers();
		compareRelayMenu();
		compareRelayChange();
		compareCursor();
	}
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
