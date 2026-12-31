// Compares the pages of RetroAchievements in Rust with the C++ code they replaced: RetroAchievementsInfo.cpp,
// RetroAchievementsGame.cpp, GuiRetroAchievements.cpp, GuiGameAchievements.cpp and GuiRetroAchievementsSettings.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "RetroAchievementsModel.h"
#include "es_rust_achievements_page.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

using Utils::RustText::append;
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

	std::string randomNumber()
	{
		switch (below(8))
		{
		case 0:
			return "";
		case 1:
			return "abc";
		default:
			return std::to_string(below(10000) - 2000);
		}
	}

	std::string upper(std::string text)
	{
		text.resize(es_text_upper(reinterpret_cast<uint8_t*>(text.data()), text.size()));
		return text;
	}

	// The old RetroAchievements::toRetroAchivementInfo
	RetroAchievementInfo oldToInfo(UserSummary& ret)
	{
		RetroAchievementInfo info;

		if (ret.Username.empty() && !ret.Status.empty())
		{
			info.error = ret.Status;
			return info;
		}

		info.userpic = "https://retroachievements.org" + ret.UserPic;
		info.rank = ret.Rank;

		if (!ret.TotalRanked.empty() && !ret.Rank.empty())
			info.rank = ret.Rank + " / " + ret.TotalRanked;

		info.points = ret.TotalPoints;
		info.totalpoints = ret.TotalTruePoints;

		if (!ret.TotalSoftcorePoints.empty())
			info.softpoints = std::to_string(Utils::String::toInteger(ret.TotalSoftcorePoints));
		else
			info.softpoints = std::to_string(Utils::String::toInteger(info.totalpoints) - Utils::String::toInteger(info.points));

		info.username = ret.Username;
		info.registered = ret.MemberSince;

		for (const auto& played : ret.RecentlyPlayed)
		{
			RetroAchievementGame rg = {};
			rg.id = played.GameID;

			if (!played.ImageIcon.empty())
				rg.badge = "http://i.retroachievements.org" + played.ImageIcon;

			rg.name = played.Title;
			rg.consoleName = played.ConsoleName;
			rg.lastplayed = played.LastPlayed;

			auto aw = ret.Awarded.find(played.GameID);
			if (aw != ret.Awarded.cend())
			{
				if (aw->second.NumAchieved == 0 && aw->second.ScoreAchieved == 0)
					continue;

				rg.wonAchievementsSoftcore = aw->second.NumAchieved;
				rg.wonAchievementsHardcore = aw->second.NumAchievedHardcore;
				rg.totalAchievements = aw->second.NumPossibleAchievements;

				rg.achievements = std::to_string(aw->second.NumAchieved) + " of " + std::to_string(aw->second.NumPossibleAchievements);

				rg.scoreSoftcore = aw->second.ScoreAchieved;
				rg.scoreHardcore = aw->second.ScoreAchievedHardcore;
				rg.possibleScore = aw->second.PossibleScore;
			}

			info.games.push_back(rg);
		}

		return info;
	}

	bool sameGame(const RetroAchievementGame& old, const EsRaGame& now)
	{
		return text(now.id) == old.id && text(now.name) == old.name && text(now.consoleName) == old.consoleName && text(now.achievements) == old.achievements && text(now.lastPlayed) == old.lastplayed && text(now.badge) == old.badge &&
		    now.scoreSoftcore == old.scoreSoftcore && now.scoreHardcore == old.scoreHardcore && now.possibleScore == old.possibleScore && now.wonAchievementsSoftcore == old.wonAchievementsSoftcore &&
		    now.wonAchievementsHardcore == old.wonAchievementsHardcore && now.totalAchievements == old.totalAchievements;
	}

	void compareOverview()
	{
		static const std::vector<std::string> pieces = { "a", "é", "漢", " ", "16", "-1", "abc", "\xC3", "Ann" };
		UserSummary summary = {};
		summary.Username = below(5) == 0 ? "" : randomText(pieces, 4);
		summary.Status = below(2) ? "" : randomText(pieces, 4);
		summary.UserPic = randomText(pieces, 4);
		summary.Rank = below(2) ? "" : randomNumber();
		summary.TotalRanked = below(2) ? "" : randomNumber();
		summary.TotalPoints = randomNumber();
		summary.TotalTruePoints = randomNumber();
		summary.TotalSoftcorePoints = below(2) ? "" : randomNumber();
		summary.MemberSince = randomText(pieces, 4);

		for (int count = below(6); count > 0; --count)
		{
			RecentGame played = {};
			played.GameID = below(3) == 0 ? randomText(pieces, 2) : std::to_string(below(4));
			played.ConsoleName = randomText(pieces, 3);
			played.Title = randomText(pieces, 4);
			played.ImageIcon = below(3) == 0 ? "" : randomText(pieces, 4);
			played.LastPlayed = randomText(pieces, 4);
			summary.RecentlyPlayed.push_back(played);
		}

		for (int count = below(6); count > 0; --count)
		{
			const std::string id = below(2) == 0 ? std::to_string(below(4)) : randomText(pieces, 2);
			Award award = {};
			award.NumPossibleAchievements = below(100);
			award.PossibleScore = below(1000);
			award.NumAchieved = below(5) == 0 ? 0 : below(100);
			award.NumAchievedHardcore = below(100);
			award.ScoreAchieved = below(5) == 0 ? 0 : below(1000);
			award.ScoreAchievedHardcore = below(1000);
			summary.Awarded[id] = award;
		}

		const RetroAchievementInfo expected = oldToInfo(summary);

		std::vector<EsRaRecent> recent;
		for (const auto& played : summary.RecentlyPlayed)
			recent.push_back({ view(played.GameID), view(played.ConsoleName), view(played.Title), view(played.ImageIcon), view(played.LastPlayed) });
		std::vector<EsRaAward> awards;
		for (const auto& [id, award] : summary.Awarded)
			awards.push_back({ view(id), award.NumPossibleAchievements, award.PossibleScore, award.NumAchieved, award.NumAchievedHardcore, award.ScoreAchieved, award.ScoreAchievedHardcore });
		const EsRaSummary input = { view(summary.Username), view(summary.Status), view(summary.UserPic), view(summary.Rank), view(summary.TotalRanked), view(summary.TotalPoints), view(summary.TotalTruePoints), view(summary.TotalSoftcorePoints), view(summary.MemberSince), recent.data(), recent.size(), awards.data(), awards.size() };

		struct Found
		{
			std::string username, points, totalPoints, softPoints, rank, userPic, registered, error;
			std::vector<RetroAchievementGame> games;
		} found;
		es_ra_overview(&input, &found, [](void* out, const EsRaOverview* shown)
		    {
			    auto& found = *static_cast<Found*>(out);
			    found.username = text(shown->username);
			    found.points = text(shown->points);
			    found.totalPoints = text(shown->totalPoints);
			    found.softPoints = text(shown->softPoints);
			    found.rank = text(shown->rank);
			    found.userPic = text(shown->userPic);
			    found.registered = text(shown->registered);
			    found.error = text(shown->error);
			    for (size_t i = 0; i < shown->gameCount; ++i)
			    {
				    const EsRaGame& game = shown->games[i];
				    RetroAchievementGame rg = {};
				    rg.id = text(game.id);
				    rg.name = text(game.name);
				    rg.consoleName = text(game.consoleName);
				    rg.achievements = text(game.achievements);
				    rg.lastplayed = text(game.lastPlayed);
				    rg.badge = text(game.badge);
				    rg.scoreSoftcore = game.scoreSoftcore;
				    rg.scoreHardcore = game.scoreHardcore;
				    rg.possibleScore = game.possibleScore;
				    rg.wonAchievementsSoftcore = game.wonAchievementsSoftcore;
				    rg.wonAchievementsHardcore = game.wonAchievementsHardcore;
				    rg.totalAchievements = game.totalAchievements;
				    found.games.push_back(rg);
			    } });

		check(found.username == expected.username && found.points == expected.points && found.totalPoints == expected.totalpoints && found.softPoints == expected.softpoints && found.rank == expected.rank && found.userPic == expected.userpic && found.registered == expected.registered && found.error == expected.error,
		    "the overview of a player");
		bool same = found.games.size() == expected.games.size();
		for (size_t i = 0; same && i < found.games.size(); ++i)
			same = sameGame(expected.games[i], { view(found.games[i].id), view(found.games[i].name), view(found.games[i].consoleName), view(found.games[i].achievements), view(found.games[i].lastplayed), view(found.games[i].badge), found.games[i].scoreSoftcore, found.games[i].scoreHardcore, found.games[i].possibleScore, found.games[i].wonAchievementsSoftcore, found.games[i].wonAchievementsHardcore, found.games[i].totalAchievements });
		check(same, "the games of the overview");
	}

	void compareEntry()
	{
		const int softcore = below(201) - 100, hardcore = below(201) - 100, possible = below(301) - 100;
		const EsRaEntryPoints points = es_ra_entry_points(softcore, hardcore, possible);
		check(points.hasSoftcore == (hardcore != softcore || hardcore == 0) && points.softcore == softcore && points.softcorePossible == possible, "the softcore points of a game");
		check(points.hasHardcore == (hardcore != 0) && points.hardcore == hardcore && points.hardcorePossible == possible, "the hardcore points of a game");

		const bool hasFile = below(2) != 0;
		static const std::vector<std::string> pieces = { "a", "é", " ", "/badge.png" };
		const std::string badge = below(2) == 0 ? "" : randomText(pieces, 4);
		const EsRaEntryLook look = es_ra_entry_look(hasFile, view(badge));
		check(text(look.badge) == (badge.empty() ? ":/cartridge.svg" : badge), "the badge of a game");
		check(text(look.activeOpacity) == (hasFile ? "1" : "0.6") && text(look.extraOpacity) == (hasFile ? "0.7" : "0.3") && look.isDimmed == !hasFile, "the look of a game");

		const std::string image = below(3) == 0 ? "" : randomText(pieces, 4);
		const std::string icon = randomText(pieces, 4);
		std::string url;
		es_ra_image_url(view(image), view(icon), &url, append);
		check(url == std::string("http://i.retroachievements.org") + (image.empty() ? icon : image), "the image of a game");

		const std::string name = randomText(pieces, 4);
		const bool earned = below(2) != 0;
		url.clear();
		es_ra_badge_url(view(name), earned, &url, append);
		check(url == "http://i.retroachievements.org/Badge/" + name + (earned ? ".png" : "_lock.png"), "the badge of an achievement");

		const std::string date1 = below(2) ? randomText(pieces, 3) : "";
		const std::string date2 = below(2) ? randomText(pieces, 3) : "";
		check(es_ra_is_unlocked(view(date1), view(date2)) == (!date1.empty() || !date2.empty()), "an achievement is unlocked");
	}

	void compareAchievementText()
	{
		static const std::vector<std::string> pieces = { "a", "é", " ", "12", "Win", "\xC3" };
		const std::string description = randomText(pieces, 4);
		const std::string points = randomText(pieces, 3);
		const std::string earned = below(2) ? randomText(pieces, 3) : "";
		const std::string earnedHardcore = below(2) ? randomText(pieces, 3) : "";

		std::string expected = description + " - Points: " + points;
		if (!earnedHardcore.empty())
			expected += "  \xEF\x82\x91  Unlocked on: " + earnedHardcore + " - HARDCORE MODE";
		else if (!earned.empty())
			expected += "  \xEF\x82\x91  Unlocked on: " + earned;

		struct Collector
		{
			std::string text;
			std::vector<std::pair<std::string, bool>> pieces;
		} foundPieces;
		es_ra_achievement_text(view(description), view(points), view(earned), view(earnedHardcore), &foundPieces, [](void* out, EsRowLabel piece)
		    {
			    auto& result = *static_cast<Collector*>(out);
			    const std::string words = text(piece.text);
			    result.text += words;
			    result.pieces.emplace_back(words, piece.isTranslated); });
		check(foundPieces.text == expected, "the text of an achievement");
		check(!foundPieces.pieces.empty() && !foundPieces.pieces.front().second, "the description is not translated");
		const int translated = !earnedHardcore.empty() ? 3 : (!earned.empty() ? 2 : 1);
		check(std::ranges::count_if(foundPieces.pieces, [](const auto& piece)
		          { return piece.second; }) == translated,
		    "the words translated in an achievement");
	}

	void compareGame()
	{
		std::vector<std::string> points;
		std::vector<EsRaGamePoints> games;
		points.reserve(5);   // the views in games point into points
		games.reserve(5);
		int user = 0, total = 0;
		for (int count = below(6); count > 0; --count)
		{
			points.push_back(randomNumber());
			const bool earned = below(2) != 0;
			games.push_back({ view(points.back()), earned });
			const int number = Utils::String::toInteger(points.back());
			if (earned)
				user += number;
			total += number;
		}
		const EsRaPointsSum sum = es_ra_points_sum(games.data(), games.size());
		check(sum.user == user && sum.total == total, "the points of a game");

		struct Collector
		{
			std::string text;
			std::vector<std::pair<std::string, bool>> pieces;
		} labels;
		es_ra_game_labels(&labels, [](void* out, EsRowLabel piece)
		    {
			    auto& result = *static_cast<Collector*>(out);
			    const std::string words = text(piece.text);
			    result.text += words;
			    result.pieces.emplace_back(words, piece.isTranslated); });
		check(labels.text == "Achievements (softcore)\nAchievements (hardcore)\nPoints", "the labels of the achievements");
		check(labels.pieces.size() == 5 && labels.pieces[0].second && !labels.pieces[1].second && labels.pieces[2].second && !labels.pieces[3].second && labels.pieces[4].second, "the labels are translated");

		const int wonSoft = below(50), wonHard = below(50), achievements = below(100), userPoints = below(10000), totalPoints = below(10000);
		std::string values;
		es_ra_game_values(wonSoft, wonHard, achievements, userPoints, totalPoints, &values, append);
		check(values == std::to_string(wonSoft) + "/" + std::to_string(achievements) + "\n" + std::to_string(wonHard) + "/" + std::to_string(achievements) + "\n" + std::to_string(userPoints) + "/" + std::to_string(totalPoints), "the values of the achievements");
	}

	void compareSummaryText()
	{
		static const std::vector<std::string> pieces = { "a", "é", " ", "12", "Ann" };
		const std::string username = randomText(pieces, 4);
		const std::string soft = randomText(pieces, 4), points = randomText(pieces, 4), rank = below(2) ? randomText(pieces, 4) : "";

		struct Collector
		{
			std::string text;
			std::vector<std::pair<std::string, bool>> pieces;
		} title, subtitle;
		es_ra_summary_title(view(username), &title, [](void* out, EsRowLabel piece)
		    {
			    auto& result = *static_cast<Collector*>(out);
			    const std::string words = text(piece.text);
			    result.text += words;
			    result.pieces.emplace_back(words, piece.isTranslated); });
		check(title.text == "RETROACHIEVEMENTS - " + username, "the title of the overview");
		check(title.pieces.size() == 3 && title.pieces[0].second && !title.pieces[1].second && !title.pieces[2].second, "the title is translated");

		es_ra_summary_subtitle(view(soft), view(points), view(rank), &subtitle, [](void* out, EsRowLabel piece)
		    {
			    auto& result = *static_cast<Collector*>(out);
			    const std::string words = text(piece.text);
			    result.text += words;
			    result.pieces.emplace_back(words, piece.isTranslated); });
		std::string expected = "Softcore points:\t" + soft + "\r\nPoints (hardcore):\t" + points;
		if (!rank.empty())
			expected += "\r\nRank:\t" + rank;
		check(subtitle.text == expected, "the subtitle of the overview");
		check(std::ranges::count_if(subtitle.pieces, [](const auto& piece)
		          { return piece.second; }) == (rank.empty() ? 2 : 3),
		    "the words translated in the subtitle");
	}

	void compareAccount()
	{
		const bool wasEnabled = below(2) != 0, enabled = below(2) != 0;
		static const std::vector<std::string> pieces = { "a", "é", " ", "bob" };
		const std::string username = randomText(pieces, 3), password = randomText(pieces, 3);
		const std::string newUsername = randomText(pieces, 3), newPassword = randomText(pieces, 3), token = randomText(pieces, 3);

		EsRaAccountSave expected = EsRaAccountSave::Nothing;
		if (enabled && (!wasEnabled || username != newUsername || password != newPassword || token.empty()))
			expected = EsRaAccountSave::TestAccount;
		else if (!enabled)
			expected = EsRaAccountSave::ClearToken;

		check(es_ra_account_save(wasEnabled, enabled, view(username), view(password), view(newUsername), view(newPassword), view(token)) == expected, "the account save");
	}

	void compareSounds()
	{
		static const std::vector<std::string> pieces = { "a", "é", " ", "Beep", "ز" };
		std::vector<std::string> installed;
		for (int count = below(5); count > 0; --count)
			installed.push_back(randomText(pieces, 4));
		std::string current;
		if (below(3) != 0)
			current = below(2) == 0 || installed.empty() ? randomText(pieces, 4) : installed[below(static_cast<int>(installed.size()))];

		struct Sound
		{
			std::string label, value;
			bool isTranslated, selected;
		};
		std::vector<Sound> found;
		const auto installedViews = Utils::RustText::views(installed);
		const bool hasSounds = es_ra_sounds({ installedViews.data(), installedViews.size() }, view(current), &found, [](void* out, const EsRaSound* sound)
		    { static_cast<std::vector<Sound>*>(out)->push_back({ text(sound->label.text), text(sound->value), sound->label.isTranslated, sound->selected }); });

		check(hasSounds == !installed.empty(), "whether sounds are shown");
		if (installed.empty())
			return;

		std::vector<Sound> expected;
		expected.push_back({ "none", "none", true, current.empty() || current == "none" });
		for (const std::string& sound : installed)
			expected.push_back({ upper(sound), sound, true, current == sound });
		if (std::ranges::none_of(expected, [](const Sound& sound)
		        { return sound.selected; }))
			expected.front().selected = true;

		bool same = found.size() == expected.size();
		for (size_t i = 0; same && i < found.size(); ++i)
			same = found[i].label == expected[i].label && found[i].value == expected[i].value && found[i].isTranslated == expected[i].isTranslated && found[i].selected == expected[i].selected;
		check(same, "the choices of the unlock sound");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 50000; ++i)
	{
		compareOverview();
		compareEntry();
		compareAchievementText();
		compareGame();
		compareSummaryText();
		compareAccount();
		compareSounds();
	}
	printf(failures == 0 ? "OK\n" : "%d FAILURES\n", failures);
	return failures == 0 ? 0 : 1;
}
