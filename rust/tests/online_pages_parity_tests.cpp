// Compares the pages of ES-ONLINE in Rust with the C++ code they replaced: OnlineAvatar.cpp, OnlineProfile.cpp,
// OnlineFilter.cpp, OnlinePageFilter.cpp, ServiceState.cpp, GuiOnline.cpp, GuiOnlinePanels.cpp, GuiOnlineProfile.cpp,
// GuiOnlineKey.cpp and GuiOnlineKeyReplace.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_online_pages.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <set>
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

	// Utils::String::trim of the old code
	std::string trim(const std::string& value)
	{
		size_t start = 0, end = value.size();
		while (start < end && std::strchr(" \t\r\n", value[start]))
			start++;
		while (end > start && std::strchr(" \t\r\n", value[end - 1]))
			end--;
		return value.substr(start, end - start);
	}

	std::string oldHost(const std::string& url)
	{
		const size_t scheme = url.find("://");
		const std::string rest = scheme == std::string::npos ? url : url.substr(scheme + 3);
		return rest.substr(0, rest.find('/'));
	}

	struct Pieces
	{
		std::string text;
		std::vector<std::string> translated;
	};

	void appendPiece(void* out, EsRowLabel piece)
	{
		auto& result = *static_cast<Pieces*>(out);
		const std::string words = text(piece.text);
		result.text += words;
		if (piece.isTranslated)
			result.translated.push_back(words);
	}

	void compareAvatarsAndColors()
	{
		static const char* FILES[] = { "ninja", "boxer", "karateka", "punk", "pirate", "monk", "wrestler", "robot", "alien", "skeleton", "cat", "knight" };
		static const uint32_t COLORS[] = { 0x4F74EEFFU, 0xE23B43FFU, 0x1FA89AFFU, 0xF2B84BFFU, 0x8A4FD0FFU, 0x5C6275FFU };

		for (int i = 0; i < 12; ++i)
			check(text(es_online_avatar_name(static_cast<size_t>(i))) == FILES[i], "avatar name");
		check(text(es_online_avatar_name(12)).empty(), "avatar out of range");
		static const std::vector<std::string> pieces = { "a", "é", "cat", "ninja", " ", "\xC3" };
		for (int i = 0; i < 1000; ++i)
		{
			const std::string name = randomText(pieces, 3);
			size_t expected = 0;
			for (size_t at = 0; at < std::size(FILES); ++at)
				if (name == FILES[at])
				{
					expected = at;
					break;
				}
			check(es_online_avatar_find(view(name)) == expected, "avatar find");
			std::string file;
			es_online_avatar_file(view(name), &file, Utils::RustText::append);
			std::string expectedFile;
			for (const char* avatar : FILES)
				if (name == avatar)
					expectedFile = std::string(":/online/") + avatar + ".png";
			check(file == expectedFile, "avatar file");
		}

		std::vector<std::string> labels;
		es_online_avatar_labels(&labels, [](void* out, EsRowLabel label)
		    { static_cast<std::vector<std::string>*>(out)->push_back(text(label.text) + (label.isTranslated ? "|t" : "|r")); });
		static const char* LABELS[] = { "NINJA|t", "BOXER|t", "KARATEKA|t", "PUNK|t", "PIRATE|t", "MONK|t", "WRESTLER|t", "ROBOT|t", "ALIEN|t", "SKELETON|t", "CAT|t", "KNIGHT|t" };
		check(labels == std::vector<std::string>(std::begin(LABELS), std::end(LABELS)), "avatar labels");

		check(es_online_profile_color_count() == std::size(COLORS), "color count");
		for (int i = 0; i < 1000; ++i)
		{
			const int32_t value = below(21) - 10;
			const int expected = std::clamp(value, 0, static_cast<int32_t>(std::size(COLORS)) - 1);
			check(static_cast<int>(es_online_profile_color(value)) == expected, "profile color");
		}
		for (size_t i = 0; i < std::size(COLORS); ++i)
			check(es_online_profile_background(i) == COLORS[i], "profile background");
	}

	struct OldFilter
	{
		std::vector<std::string> games;
		std::vector<std::string> genres;
		size_t chosen = 0;

		explicit OldFilter(std::vector<std::string> list)
		    : games(std::move(list))
		{
			genres = { "" };
			for (const char* genre : { "fight", "race", "action" })
				if (std::ranges::find(games, genre) != games.cend())
					genres.emplace_back(genre);
		}

		void choose(size_t genre)
		{
			chosen = std::min(genre, genres.size() - 1);
		}

		size_t next(int step) const
		{
			const auto count = static_cast<int>(genres.size());
			return static_cast<size_t>((static_cast<int>(chosen) + step + count) % count);
		}

		bool shows(size_t game) const
		{
			return chosen == 0 || games[game] == genres[chosen];
		}

		std::vector<size_t> shown() const
		{
			std::vector<size_t> result;
			for (size_t game = 0; game < games.size(); ++game)
				if (shows(game))
					result.push_back(game);
			return result;
		}
	};

	void compareFilters()
	{
		static const std::vector<std::string> genres = { "fight", "race", "action", "other", "" };
		for (int round = 0; round < 5000; ++round)
		{
			std::vector<std::string> games;
			for (int count = below(12); count > 0; --count)
				games.push_back(genres[static_cast<size_t>(below(static_cast<int>(genres.size())))]);
			OldFilter old(games);
			std::vector<EsText> views;
			for (const auto& game : games)
				views.push_back(view(game));
			EsOnlineFilter* filter = es_online_filter_new(views.data(), views.size());
			check(es_online_filter_genre_count(filter) == old.genres.size(), "filter genres count");
			for (size_t i = 0; i < old.genres.size(); ++i)
			{
				std::string found;
				es_online_filter_genre(filter, i, &found, Utils::RustText::append);
				check(found == old.genres[i], "filter genre");
			}
			check(es_online_filter_is_useful(filter) == (old.genres.size() > 2), "filter useful");
			for (int step = 0; step < 20; ++step)
			{
				if (below(2))
				{
					const size_t genre = static_cast<size_t>(below(static_cast<int>(old.genres.size()) + 2));
					old.choose(genre);
					es_online_filter_choose(filter, genre);
				}
				check(es_online_filter_chosen(filter) == old.chosen, "filter chosen");
				for (const int direction : { -1, 0, 1 })
					check(es_online_filter_next(filter, direction) == old.next(direction), "filter next");
				std::vector<size_t> found;
				es_online_filter_shown(filter, &found, [](void* out, size_t game)
				    { static_cast<std::vector<size_t>*>(out)->push_back(game); });
				check(found == old.shown(), "filter shown");
				for (size_t game = 0; game < games.size(); ++game)
					check(es_online_filter_shows(filter, game) == old.shows(game), "filter shows");
			}
			es_online_filter_free(filter);
		}

		static const char* GENRES[] = { "fight", "race", "action", "other" };
		static const char* NAMES[] = { "FIGHTING", "RACING", "ACTION", "ALL KINDS" };
		for (size_t i = 0; i < std::size(GENRES); ++i)
		{
			const EsRowLabel label = es_online_genre_name(view(GENRES[i]));
			check(text(label.text) == NAMES[i] && label.isTranslated, "genre name");
		}
	}

	void compareServices()
	{
		static const std::vector<std::string> pieces = { "a", "é", " ", "ann", "https://", "scores.example.org", "/es", " · ", "\t" };
		for (int i = 0; i < 5000; ++i)
		{
			const bool hasProfile = below(2) != 0;
			const std::string name = randomText(pieces, 4), friendCode = randomText(pieces, 4);
			const std::string expectedOnline = hasProfile ? name + " · " + friendCode : "NOT CONFIGURED";
			Pieces online;
			es_online_service_online(hasProfile, view(name), view(friendCode), &online, appendPiece);
			check(online.text == expectedOnline, "service online");

			const std::string rawUrl = randomText(pieces, 5);
			const std::string trimmedUrl = trim(rawUrl);
			const std::string host = oldHost(trimmedUrl);
			Pieces challenges;
			es_online_service_challenges(view(rawUrl), &challenges, appendPiece);
			check(challenges.text == (host.empty() ? "NOT CONFIGURED" : host), "service challenges");

			const std::string username = randomText(pieces, 4);
			const bool enabled = below(2) != 0;
			const std::string player = trim(username);
			const std::string expectedAchievements = player.empty() ? "NOT CONFIGURED" : (enabled ? player : "DISABLED");
			Pieces achievements;
			es_online_service_achievements(view(username), enabled, &achievements, appendPiece);
			check(achievements.text == expectedAchievements, "service achievements");

			Pieces netplay;
			es_online_service_netplay(enabled, &netplay, appendPiece);
			check(netplay.text == (enabled ? "ENABLED" : "DISABLED"), "service netplay");

			const bool paired = below(2) != 0;
			const std::string url = randomText(pieces, 3);
			const std::string expectedRomm = url.empty() ? "NOT CONFIGURED" : (!enabled ? "DISABLED" : (!paired ? "NOT PAIRED" : (username.empty() ? "PAIRED" : "PAIRED AS " + username)));
			Pieces romm;
			es_online_service_romm(view(url), enabled, paired, view(username), &romm, appendPiece);
			check(romm.text == expectedRomm, "service romm");
		}
	}

	void compareHome()
	{
		struct Panel
		{
			std::string kind, name, details;
			uint32_t color;
		};
		std::vector<Panel> found;
		for (size_t i = 0; i < es_online_home_panel_count(); ++i)
		{
			const EsOnlinePanel panel = es_online_home_panel(i);
			found.push_back({ std::to_string(static_cast<int>(panel.kind)), text(panel.name.text) + (panel.name.isTranslated ? "|t" : "|r"), text(panel.details.text) + (panel.details.isTranslated ? "|t" : "|r"), panel.color });
		}
		const std::vector<Panel> expected = {
			{ "0", "VERSUS|t", "One against one, fights and races|t", 0xE23B43FFU },
			{ "1", "CO-OP|t", "Two players, on the same side|t", 0x1FA89AFFU },
			{ "2", "CHALLENGES|t", "One credit, the best score|t", 0xF2B84BFFU },
			{ "3", "PROFILE|t", "Your name and your avatar|t", 0x4F74EEFFU },
		};
		bool same = found.size() == expected.size();
		for (size_t i = 0; same && i < found.size(); ++i)
			same = found[i].kind == expected[i].kind && found[i].name == expected[i].name && found[i].details == expected[i].details && found[i].color == expected[i].color;
		check(same, "home panels");

		for (int i = 0; i < 1000; ++i)
		{
			const size_t count = static_cast<size_t>(1 + below(8));
			const size_t cursor = static_cast<size_t>(below(static_cast<int>(count)));
			const int x = below(3) - 1, y = below(3) - 1;
			const size_t expectedNext = static_cast<size_t>((static_cast<int>(cursor) + x + y + static_cast<int>(count)) % static_cast<int>(count));
			check(es_online_home_move(cursor, x, y, count) == expectedNext, "home move");

			std::vector<float> openness(count);
			for (float& value : openness)
				value = static_cast<float>(below(101)) / 100.0f;
			std::vector<float> oldOpenness = openness;
			const int delta = below(200) - 50;
			const float step = static_cast<float>(delta) / 180.0f;
			for (size_t place = 0; place < count; ++place)
				oldOpenness[place] = std::clamp(oldOpenness[place] + (place == cursor ? step : -step), 0.0F, 1.0F);
			es_online_home_openness(openness.data(), openness.size(), cursor, delta);
			check(openness == oldOpenness, "home openness");
		}
	}

	int oldPlace(int place, size_t& avatar, size_t& color, int x, int y, size_t avatarCount, size_t colorCount)
	{
		switch (place)
		{
		case 0:
		case 1:
			if (x > 0)
				place = place == 1 ? 3 : 2;
			else if (y != 0)
				place = y > 0 ? 1 : 0;
			break;
		case 2:
		{
			const int at = static_cast<int>(avatar);
			const int column = at % 4 + x;
			const int next = at + x + y * 4;
			if (column < 0)
				place = 0;
			else if (next >= static_cast<int>(avatarCount) && y > 0)
				place = 3;
			else if (column < 4 && next >= 0 && next < static_cast<int>(avatarCount))
				avatar = static_cast<size_t>(next);
			break;
		}
		case 3:
		{
			const int next = static_cast<int>(color) + x;
			if (y < 0)
				place = 2;
			else if (next < 0)
				place = 1;
			else if (next >= static_cast<int>(colorCount))
				place = 4;
			else
				color = static_cast<size_t>(next);
			break;
		}
		case 4:
			if (x < 0)
				place = 3;
			else if (y < 0)
				place = 2;
			break;
		}
		return place;
	}

	void compareProfile()
	{
		check(static_cast<int>(es_online_profile_initial_place(true)) == 0, "profile starts on name");
		check(static_cast<int>(es_online_profile_initial_place(false)) == 2, "profile starts on avatars");
		check(static_cast<int>(es_online_profile_choose(EsOnlineProfilePlace::Name)) == 0, "profile choose name");
		check(static_cast<int>(es_online_profile_choose(EsOnlineProfilePlace::Key)) == 1, "profile choose key");
		check(static_cast<int>(es_online_profile_choose(EsOnlineProfilePlace::Avatars)) == 2, "profile choose avatars");
		check(static_cast<int>(es_online_profile_choose(EsOnlineProfilePlace::Colors)) == 3, "profile choose colors");
		check(static_cast<int>(es_online_profile_choose(EsOnlineProfilePlace::Save)) == 4, "profile choose save");

		static const std::vector<std::string> pieces = { "", "a", "é", "..." };
		for (int i = 0; i < 20000; ++i)
		{
			const std::string cleaned = randomText(pieces, 3);
			const EsOnlineProfilePlace place = static_cast<EsOnlineProfilePlace>(below(5));
			const int expectedAfter = cleaned.empty() ? static_cast<int>(place) : 2;
			check(static_cast<int>(es_online_profile_after_name(view(cleaned), place)) == expectedAfter, "profile after name");
			check(es_online_profile_can_save(view(cleaned)) == !cleaned.empty(), "profile can save");

			const EsOnlineProfilePlace start = static_cast<EsOnlineProfilePlace>(below(5));
			size_t avatar = static_cast<size_t>(below(12)), color = static_cast<size_t>(below(6));
			const int x = below(3) - 1, y = below(3) - 1;
			size_t oldAvatar = avatar, oldColor = color;
			const int expected = oldPlace(static_cast<int>(start), oldAvatar, oldColor, x, y, 12, 6);
			const EsOnlineProfileMove found = es_online_profile_move(start, avatar, color, x, y, 12, 6);
			check(static_cast<int>(found.place) == expected && found.avatar == oldAvatar && found.color == oldColor, "profile move");
		}
	}

	void compareKey()
	{
		for (int hasProfile = 0; hasProfile < 2; ++hasProfile)
		{
			struct Action
			{
				int kind;
				std::string name, details;
			};
			std::vector<Action> found;
			es_online_key_actions(hasProfile != 0, &found, [](void* out, const EsOnlineKeyAction* action)
			    { static_cast<std::vector<Action>*>(out)->push_back({ static_cast<int>(action->kind), text(action->name.text) + (action->name.isTranslated ? "|t" : "|r"), text(action->details.text) + (action->details.isTranslated ? "|t" : "|r") }); });
			std::vector<Action> expected = { { 0, "TYPE MY KEY|t", "You already have a profile on another computer|t" } };
			if (hasProfile)
			{
				expected.push_back({ 1, "REPLACE MY KEY|t", "Somebody else may know it|t" });
				expected.push_back({ 2, "DELETE MY PROFILE|t", "From the server and from this computer|t" });
			}
			bool same = found.size() == expected.size();
			for (size_t i = 0; same && i < found.size(); ++i)
				same = found[i].kind == expected[i].kind && found[i].name == expected[i].name && found[i].details == expected[i].details;
			check(same, "key actions");
		}

		static const std::vector<std::string> pieces = { "", "a", "é", "0123-4567", "own" };
		for (int i = 0; i < 20000; ++i)
		{
			const size_t count = static_cast<size_t>(1 + below(3));
			const size_t cursor = static_cast<size_t>(below(static_cast<int>(count)));
			const int y = below(3) - 1;
			const size_t expectedMove = static_cast<size_t>(std::clamp(static_cast<int>(cursor) + y, 0, static_cast<int>(count) - 1));
			check(es_online_key_move(cursor, y, count) == expectedMove, "key move");

			const std::string cleaned = randomText(pieces, 3), own = randomText(pieces, 3);
			const bool hasProfile = below(2) != 0;
			int expectedUse = 1;
			if (cleaned.empty())
				expectedUse = 0;
			else if (cleaned == own || !hasProfile)
				expectedUse = 1;
			else
				expectedUse = 2;
			check(static_cast<int>(es_online_key_use(view(cleaned), view(own), hasProfile)) == expectedUse, "key use");
		}

		static const char* MESSAGES[] = {
			"CHOOSE A NAME FIRST: 3 TO 12 LETTERS OR DIGITS.",
			"This is not a key. It has 20 letters or digits.",
			"The key shown on this page will be replaced. Without a copy of it, its profile is lost. Continue?",
			"Your name, your avatar, your friend code and your key will be deleted. This cannot be undone. Continue?",
			"You keep your ranking, with a new key and a new friend code. The old key will not work anymore. Continue?",
			"Here is your new key. Write it down, and type it on your other computers."
		};
		for (int i = 0; i < 6; ++i)
		{
			const EsRowLabel label = es_online_message(static_cast<EsOnlineMessage>(i));
			check(text(label.text) == MESSAGES[i] && label.isTranslated, "online message");
		}
	}
}   // namespace

int main()
{
	compareAvatarsAndColors();
	compareFilters();
	compareServices();
	compareHome();
	compareProfile();
	compareKey();
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
