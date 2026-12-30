#include "RetroAchievementsData.h"

// What the answers of RetroAchievements say, without any request, so that the unit tests can run it.
// The JSON documents are read in Rust (retro_achievements.rs): this file only copies the fields the
// API gave into the model structures. A field that is missing or has a wrong type is empty, and an
// answer that cannot be read gives false.

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	std::string gameText(const EsRaGame* game, EsRaGameText field)
	{
		std::string text;
		es_ra_game_text(game, field, &text, append);
		return text;
	}

	std::string achievementText(const EsRaGame* game, size_t index, EsRaAchievementText field)
	{
		std::string text;
		es_ra_game_achievement_text(game, index, field, &text, append);
		return text;
	}

	Achievement readAchievement(const EsRaGame* game, size_t index)
	{
		Achievement item;
		item.ID = achievementText(game, index, ES_RA_ACHIEVEMENT_ID);
		item.NumAwarded = achievementText(game, index, ES_RA_ACHIEVEMENT_NUM_AWARDED);
		item.NumAwardedHardcore = achievementText(game, index, ES_RA_ACHIEVEMENT_NUM_AWARDED_HARDCORE);
		item.Title = achievementText(game, index, ES_RA_ACHIEVEMENT_TITLE);
		item.Description = achievementText(game, index, ES_RA_ACHIEVEMENT_DESCRIPTION);
		item.Points = achievementText(game, index, ES_RA_ACHIEVEMENT_POINTS);
		item.TrueRatio = achievementText(game, index, ES_RA_ACHIEVEMENT_TRUE_RATIO);
		item.Author = achievementText(game, index, ES_RA_ACHIEVEMENT_AUTHOR);
		item.DateModified = achievementText(game, index, ES_RA_ACHIEVEMENT_DATE_MODIFIED);
		item.DateCreated = achievementText(game, index, ES_RA_ACHIEVEMENT_DATE_CREATED);
		item.BadgeName = achievementText(game, index, ES_RA_ACHIEVEMENT_BADGE_NAME);
		item.DisplayOrder = es_ra_game_achievement_display_order(game, index);
		item.DateEarned = achievementText(game, index, ES_RA_ACHIEVEMENT_DATE_EARNED);
		item.DateEarnedHardcore = achievementText(game, index, ES_RA_ACHIEVEMENT_DATE_EARNED_HARDCORE);
		return item;
	}

	void addHash(void* out, int32_t game, EsText hash) noexcept
	{
		(*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(hash)] = std::to_string(game);
	}
}   // namespace

// Earned achievements first, hardcore before softcore, then the display order of the game.
bool RetroAchievementsData::parseGame(const std::string& json, GameInfoAndUserProgress& ret)
{
	EsRaGame* game = es_ra_game_parse(view(json));
	if (game == nullptr)
		return false;

	ret.ID = es_ra_game_int(game, ES_RA_GAME_ID);
	ret.Title = gameText(game, ES_RA_GAME_TITLE);
	ret.ConsoleID = es_ra_game_int(game, ES_RA_GAME_CONSOLE_ID);
	ret.ForumTopicID = es_ra_game_int(game, ES_RA_GAME_FORUM_TOPIC_ID);
	ret.Flags = es_ra_game_int(game, ES_RA_GAME_FLAGS);
	ret.ImageIcon = gameText(game, ES_RA_GAME_IMAGE_ICON);
	ret.ImageTitle = gameText(game, ES_RA_GAME_IMAGE_TITLE);
	ret.ImageIngame = gameText(game, ES_RA_GAME_IMAGE_INGAME);
	ret.ImageBoxArt = gameText(game, ES_RA_GAME_IMAGE_BOX_ART);
	ret.Publisher = gameText(game, ES_RA_GAME_PUBLISHER);
	ret.Developer = gameText(game, ES_RA_GAME_DEVELOPER);
	ret.Genre = gameText(game, ES_RA_GAME_GENRE);
	ret.Released = gameText(game, ES_RA_GAME_RELEASED);
	ret.ConsoleName = gameText(game, ES_RA_GAME_CONSOLE_NAME);
	ret.NumDistinctPlayersCasual = gameText(game, ES_RA_GAME_NUM_DISTINCT_PLAYERS_CASUAL);
	ret.NumDistinctPlayersHardcore = gameText(game, ES_RA_GAME_NUM_DISTINCT_PLAYERS_HARDCORE);
	ret.NumAchievements = es_ra_game_int(game, ES_RA_GAME_NUM_ACHIEVEMENTS);
	ret.NumAwardedToUser = es_ra_game_int(game, ES_RA_GAME_NUM_AWARDED_TO_USER);
	ret.NumAwardedToUserHardcore = es_ra_game_int(game, ES_RA_GAME_NUM_AWARDED_TO_USER_HARDCORE);
	ret.UserCompletion = gameText(game, ES_RA_GAME_USER_COMPLETION);
	ret.UserCompletionHardcore = gameText(game, ES_RA_GAME_USER_COMPLETION_HARDCORE);

	ret.Achievements.clear();
	const size_t count = es_ra_game_achievements_count(game);
	ret.Achievements.reserve(count);
	for (size_t i = 0; i < count; ++i)
		ret.Achievements.push_back(readAchievement(game, i));

	es_ra_game_free(game);
	return true;
}

// The score and rank pair of the player.
bool RetroAchievementsData::parseRank(const std::string& json, UserRankAndScore& ret)
{
	int32_t score = 0;
	int32_t softcoreScore = 0;
	int32_t totalRanked = 0;
	std::string rank;
	if (!es_ra_rank_parse(view(json), &score, &softcoreScore, &totalRanked, &rank, append))
		return false;

	ret.Score = score;
	ret.SoftcoreScore = softcoreScore;
	ret.Rank = rank;
	ret.TotalRanked = totalRanked;
	return true;
}

// True when the account is right. Gives its token, else why it is refused.
bool RetroAchievementsData::parseLogin(const std::string& json, std::string& tokenOrError)
{
	std::string result;
	const bool isRight = es_ra_login_parse(view(json), view(tokenOrError), &result, append);
	tokenOrError = std::move(result);
	return isRight;
}

std::map<std::string, std::string> RetroAchievementsData::parseHashes(const std::string& official, const std::string& library)
{
	std::map<std::string, std::string> hashes;
	es_achievements_hashes(view(official), view(library), &hashes, addHash);
	return hashes;
}
