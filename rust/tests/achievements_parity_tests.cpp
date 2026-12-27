// Compares what the JSON of Rust reads in the answers of RetroAchievements with the C++ code it replaced (reference/),
// on made-up answers. Built with -DES_TESTS=ON, run with ctest.

#include "RetroAchievementsData.h"
#include "reference/Achievements.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	// Half of the answers have wrong parts
	bool hasErrors = false;

	// The value of a field: a right one most of the time
	std::string field(const char* name, const std::string& value)
	{
		if (hasErrors && oneIn(25))
			return "";
		return std::string("\"") + name + "\":" + (hasErrors && oneIn(40) ? pick({ "null", "7", "\"x\"", "[]", "{}", "[null]", "[{}]", "true", "-1", "1.5", "500000" }) : value) + ",";
	}

	std::string object(std::string fields)
	{
		return "{" + fields + "\"end\":0}";
	}

	std::string quoted(const std::string& text)
	{
		return "\"" + text + "\"";
	}

	template <typename Item>
	std::string list(size_t most, const Item& item)
	{
		std::string text;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			text += (text.empty() ? "" : ",") + item();
		return "[" + text + "]";
	}

	std::string damaged(std::string text)
	{
		if (hasErrors && oneIn(30))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	// The site gives numbers and texts for the same fields
	std::string randomValue()
	{
		return pick({ "0", "7", "\"12\"", "\"\"", "\"Sonic\"", "\"\\u00c9t\\u00e9\"", "\"/Images/1.png\"", "null", "true", "-3", "\"2024-01-02 03:04:05\"", "1.5" });
	}

	std::string record(const std::vector<const char*>& names)
	{
		std::string fields;
		for (const char* name : names)
			if (!oneIn(8))
				fields += field(name, randomValue());
		return fields;
	}

	// An object with a number for the key of each value
	template <typename Item>
	std::string keyed(size_t most, const Item& item)
	{
		std::string text;
		size_t key = 1;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			text += (text.empty() ? "\"" : ",\"") + std::to_string(key++) + "\":" + item();
		return "{" + text + "}";
	}

	std::string randomGame()
	{
		const std::string achievements = keyed(6, []
		    { return object(record({ "ID", "NumAwarded", "NumAwardedHardcore", "Title", "Description", "Points", "TrueRatio", "Author", "DateModified", "DateCreated", "BadgeName", "DisplayOrder", "DateEarned", "DateEarnedHardcore" })); });
		return object(record({ "ID", "Title", "ConsoleID", "ForumTopicID", "Flags", "ImageIcon", "ImageTitle", "ImageIngame", "ImageBoxArt", "Publisher", "Developer", "Genre", "Released", "ConsoleName", "NumDistinctPlayersCasual", "NumDistinctPlayersHardcore", "NumAchievements", "NumAwardedToUser", "NumAwardedToUserHardcore", "UserCompletion", "UserCompletionHardcore" }) + field("Achievements", achievements));
	}

	std::string randomSummary()
	{
		const std::string played = list(3, []
		    { return object(record({ "GameID", "ConsoleID", "ConsoleName", "Title", "ImageIcon", "LastPlayed", "MyVote" })); });
		const std::string awarded = keyed(3, []
		    { return object(record({ "NumPossibleAchievements", "PossibleScore", "NumAchieved", "ScoreAchieved", "NumAchievedHardcore", "ScoreAchievedHardcore" })); });
		const std::string achievements = keyed(2, []
		    { return keyed(3, []
			      { return object(record({ "ID", "GameID", "GameTitle", "Description", "Points", "BadgeName", "IsAwarded", "DateAwarded", "HardcoreAchieved" })); }); });
		return object(record({ "RecentlyPlayedCount", "MemberSince", "RichPresenceMsg", "LastGameID", "ContribCount", "ContribYield", "TotalTruePoints", "TotalSoftcorePoints", "TotalPoints", "Permissions", "Untracked", "ID", "UserWallActive", "Motto", "Rank", "TotalRanked", "Points", "UserPic", "Status" }) + field("RecentlyPlayed", played) + field("Awarded", awarded) + field("RecentAchievements", achievements));
	}

	void add(std::string& text, const std::string& value)
	{
		text += value + "|";
	}

	void add(std::string& text, int value)
	{
		text += std::to_string(value) + "|";
	}

	std::string describe(const GameInfoAndUserProgress& game)
	{
		std::string text;
		add(text, game.ID);
		add(text, game.Title);
		add(text, game.ConsoleID);
		add(text, game.ForumTopicID);
		add(text, game.Flags);
		add(text, game.ImageIcon);
		add(text, game.ImageTitle);
		add(text, game.ImageIngame);
		add(text, game.ImageBoxArt);
		add(text, game.Publisher);
		add(text, game.Developer);
		add(text, game.Genre);
		add(text, game.Released);
		add(text, game.ConsoleName);
		add(text, game.NumDistinctPlayersCasual);
		add(text, game.NumDistinctPlayersHardcore);
		add(text, game.NumAchievements);
		add(text, game.NumAwardedToUser);
		add(text, game.NumAwardedToUserHardcore);
		add(text, game.UserCompletion);
		add(text, game.UserCompletionHardcore);
		for (const Achievement& item : game.Achievements)
		{
			add(text, item.ID);
			add(text, item.NumAwarded);
			add(text, item.NumAwardedHardcore);
			add(text, item.Title);
			add(text, item.Description);
			add(text, item.Points);
			add(text, item.TrueRatio);
			add(text, item.Author);
			add(text, item.DateModified);
			add(text, item.DateCreated);
			add(text, item.BadgeName);
			add(text, item.DisplayOrder);
			add(text, item.DateEarned);
			add(text, item.DateEarnedHardcore);
		}
		return text;
	}

	std::string describe(const UserSummary& user)
	{
		std::string text;
		add(text, user.RecentlyPlayedCount);
		add(text, user.MemberSince);
		add(text, user.RichPresenceMsg);
		add(text, user.LastGameID);
		add(text, user.ContribCount);
		add(text, user.ContribYield);
		add(text, user.TotalTruePoints);
		add(text, user.TotalSoftcorePoints);
		add(text, user.TotalPoints);
		add(text, user.Permissions);
		add(text, user.Untracked);
		add(text, user.ID);
		add(text, user.UserWallActive);
		add(text, user.Motto);
		add(text, user.Rank);
		add(text, user.TotalRanked);
		add(text, user.Points);
		add(text, user.UserPic);
		add(text, user.Status);
		for (const RecentGame& item : user.RecentlyPlayed)
		{
			add(text, item.GameID);
			add(text, item.ConsoleID);
			add(text, item.ConsoleName);
			add(text, item.Title);
			add(text, item.ImageIcon);
			add(text, item.LastPlayed);
			add(text, item.MyVote);
		}
		for (const auto& [name, item] : user.Awarded)
		{
			add(text, name);
			add(text, item.NumPossibleAchievements);
			add(text, item.PossibleScore);
			add(text, item.NumAchieved);
			add(text, item.ScoreAchieved);
			add(text, item.NumAchievedHardcore);
			add(text, item.ScoreAchievedHardcore);
		}
		for (const auto& [name, items] : user.RecentAchievements)
		{
			add(text, name);
			for (const RecentAchievement& item : items)
			{
				add(text, item.ID);
				add(text, item.GameID);
				add(text, item.GameTitle);
				add(text, item.Description);
				add(text, item.Points);
				add(text, item.BadgeName);
				add(text, item.IsAwarded);
				add(text, item.DateAwarded);
				add(text, item.HardcoreAchieved);
			}
		}
		return text;
	}

	std::string describe(const UserRankAndScore& user)
	{
		return std::to_string(user.Score) + "|" + std::to_string(user.SoftcoreScore) + "|" + user.Rank + "|" + std::to_string(user.TotalRanked);
	}

	struct Counts
	{
		size_t read = 0;
		size_t hashes = 0;
		size_t stopped = 0;
	};

	template <typename Answer>
	void compareAnswer(const std::string& json, bool (*parse)(const std::string&, Answer&), bool (*oldParse)(const std::string&, Answer&), Counts& counts)
	{
		Answer answer{};
		Answer old{};
		const bool isRead = parse(json, answer);
		try
		{
			CHECK(isRead == oldParse(json, old), json);
			CHECK(describe(answer) == describe(old), json);
			counts.read += isRead ? 1 : 0;
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	void compareLogin(Counts& counts)
	{
		const std::string json = damaged(object(field("Success", pick({ "true", "false", "1", "null" })) + (oneIn(4) ? "" : field("Token", quoted("abc"))) + (oneIn(4) ? "" : field("Error", quoted("Wrong")))));
		std::string text = "before";
		std::string old = "before";
		const bool isRight = RetroAchievementsData::parseLogin(json, text);
		try
		{
			CHECK(isRight == OldRetroAchievementsData::parseLogin(json, old) && text == old, json);
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	void compareHashes(Counts& counts)
	{
		const std::string official = damaged(object(field("Response", keyed(6, []
		                                                              { return pick({ "\"Sonic\"", "\"\"", "7" }); }))));
		const std::string library = damaged(object(field("MD5List", object(field("0a1b", pick({ "1", "2", "3", "4", "7", "-1", "1.5" })) + field("0C2d", pick({ "1", "2", "3", "4", "7", "-1", "1.5" })) + field("0c2D", pick({ "1", "2", "3", "4", "7", "-1", "1.5" })) + field("ff", "\"1\"")))));
		const auto hashes = RetroAchievementsData::parseHashes(official, library);
		try
		{
			CHECK(hashes == OldRetroAchievementsData::parseHashes(official, library), official + library);
			counts.hashes += hashes.size();
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	void compare(Counts& counts)
	{
		hasErrors = oneIn(2);
		compareAnswer(damaged(randomGame()), RetroAchievementsData::parseGame, OldRetroAchievementsData::parseGame, counts);
		compareAnswer(damaged(randomSummary()), RetroAchievementsData::parseSummary, OldRetroAchievementsData::parseSummary, counts);
		compareAnswer(damaged(object(record({ "Score", "SoftcoreScore", "Rank", "TotalRanked" }))), RetroAchievementsData::parseRank, OldRetroAchievementsData::parseRank, counts);
		compareLogin(counts);
		compareHashes(counts);
	}
}   // namespace

int main()
{
	Counts counts;
	for (int i = 0; i < 4000; ++i)
		compare(counts);

	std::printf("%zu answers and %zu hashes compared, %zu answers that could stop the program\n", counts.read, counts.hashes, counts.stopped);
	CHECK(counts.read > 8000 && counts.hashes > 3000, "too few answers to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
