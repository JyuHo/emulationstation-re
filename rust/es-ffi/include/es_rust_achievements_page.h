#pragma once
#ifndef ES_RUST_ACHIEVEMENTS_PAGE_H
#define ES_RUST_ACHIEVEMENTS_PAGE_H

// Part of es_rust.h: what the pages of RetroAchievements say (es-utils/src/achievements_page.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	// The texts come in pieces, put end to end
	typedef void (*EsAchievementsSay)(void* context, EsRowLabel piece);

	// One game that the player started lately
	struct EsRaRecent
	{
		EsText gameID;
		EsText consoleName;
		EsText title;
		EsText imageIcon;
		EsText lastPlayed;
	};
	// What the player won in one game
	struct EsRaAward
	{
		EsText gameID;
		int32_t possibleAchievements;
		int32_t possibleScore;
		int32_t achieved;
		int32_t achievedHardcore;
		int32_t scoreAchieved;
		int32_t scoreAchievedHardcore;
	};
	// The answer of the user summary, as the page reads it
	struct EsRaSummary
	{
		EsText username;
		EsText status;
		EsText userPic;
		EsText rank;
		EsText totalRanked;
		EsText totalPoints;
		EsText totalTruePoints;
		EsText totalSoftcorePoints;
		EsText memberSince;
		const EsRaRecent* recentlyPlayed;
		size_t recentlyPlayedCount;
		const EsRaAward* awarded;
		size_t awardedCount;
	};
	struct EsRaGame
	{
		EsText id;
		EsText name;
		EsText consoleName;
		EsText achievements;
		EsText lastPlayed;
		EsText badge;
		int32_t scoreSoftcore;
		int32_t scoreHardcore;
		int32_t possibleScore;
		int32_t wonAchievementsSoftcore;
		int32_t wonAchievementsHardcore;
		int32_t totalAchievements;
	};
	struct EsRaOverview
	{
		EsText username;
		EsText points;
		EsText totalPoints;
		EsText softPoints;
		EsText rank;
		EsText userPic;
		EsText registered;
		EsText error;
		const EsRaGame* games;
		size_t gameCount;
	};
	typedef void (*EsSetRaOverview)(void* out, const EsRaOverview* overview);   // must not throw
	void es_ra_overview(const EsRaSummary* summary, void* out, EsSetRaOverview set);

	void es_ra_summary_title(EsText username, void* out, EsAchievementsSay say);
	void es_ra_summary_subtitle(EsText softPoints, EsText points, EsText rank, void* out, EsAchievementsSay say);

	// The points written under the name of a game
	struct EsRaEntryPoints
	{
		bool hasSoftcore;
		int32_t softcore;
		int32_t softcorePossible;
		bool hasHardcore;
		int32_t hardcore;
		int32_t hardcorePossible;
	};
	EsRaEntryPoints es_ra_entry_points(int32_t scoreSoftcore, int32_t scoreHardcore, int32_t possibleScore);

	// How a game of the overview is shown
	struct EsRaEntryLook
	{
		EsText badge;
		EsText activeOpacity;
		EsText extraOpacity;
		bool isDimmed;
	};
	EsRaEntryLook es_ra_entry_look(bool hasFile, EsText badge);

	void es_ra_image_url(EsText image, EsText icon, void* out, EsAppend append);
	bool es_ra_is_unlocked(EsText earned, EsText earnedHardcore);
	void es_ra_badge_url(EsText name, bool isEarned, void* out, EsAppend append);
	void es_ra_achievement_text(EsText description, EsText points, EsText earned, EsText earnedHardcore, void* out, EsAchievementsSay say);
	void es_ra_game_labels(void* out, EsAchievementsSay say);
	void es_ra_game_values(int32_t wonSoftcore, int32_t wonHardcore, int32_t total, int32_t userPoints, int32_t totalPoints, void* out, EsAppend append);

	struct EsRaGamePoints
	{
		EsText points;
		bool isEarned;
	};
	struct EsRaPointsSum
	{
		int32_t user;
		int32_t total;
	};
	EsRaPointsSum es_ra_points_sum(const EsRaGamePoints* games, size_t count);

	enum class EsRaAccountSave : uint8_t
	{
		Nothing,
		ClearToken,
		TestAccount,
	};
	EsRaAccountSave es_ra_account_save(bool wasEnabled, bool enabled, EsText username, EsText password, EsText newUsername, EsText newPassword, EsText token);

	struct EsRaSound
	{
		EsRowLabel label;
		EsText value;
		bool selected;
	};
	typedef void (*EsAddRaSound)(void* out, const EsRaSound* sound);
	// False when no sound is installed
	bool es_ra_sounds(EsTexts installed, EsText current, void* out, EsAddRaSound add);
	// The points and the percentages of the pages of RetroAchievements (es-utils/src/achievements_page.rs)
	void es_ra_entry_points_text(const EsRaEntryPoints* points, EsText softcoreTemplate, EsText hardcoreTemplate, void* out, EsAppend append);
	void es_ra_progress_text(EsText textTemplate, int32_t percent, int32_t won, int32_t total, void* out, EsAppend append);

}

#endif   // ES_RUST_ACHIEVEMENTS_PAGE_H
