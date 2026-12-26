#pragma once
#ifndef ES_RUST_ACHIEVEMENTS_H
#define ES_RUST_ACHIEVEMENTS_H

// Part of es_rust.h: the windows of RetroAchievements (es-utils/src/achievements_window.rs).

#include <cstdint>

extern "C"
{
	// One game, or one achievement: a picture, then a title above a smaller text
	struct EsAchievementsRow
	{
		float height;
		float lines[4];     // empty, title, text, empty, as parts of the height
		float columns[2];   // the picture then the space after it, as parts of the window
		float picture;      // in pixels
	};
	EsAchievementsRow es_achievements_row(float screenWidth, float screenHeight, float title, float text);

	struct EsAchievementsWon
	{
		int32_t softcore;
		int32_t hardcore;
		int32_t total;
	};
	int32_t es_achievements_percent(EsAchievementsWon won);

	struct EsAchievementsBar
	{
		float x;
		float y;
		float width;
		float height;
		float softcore;   // the length of each color, 0 if it is not seen
		float hardcore;
		float textX;
		float textY;
		float textWidth;
	};
	EsAchievementsBar es_achievements_bar(float width, float height, float screenHeight, EsAchievementsWon won);

	// The sizes of the texts above the achievements of a game
	struct EsAchievementsSummary
	{
		float width;   // of the window
		float line;
		float letter;
		float labels;
		float values;
	};
	// Their places, from the left of the window and the top of the summary
	struct EsAchievementsPlaces
	{
		float dot;
		float dotsX;
		float dotsY[2];
		float labelsX;
		float valuesX;
		float barX;
		float barY;
		float barWidth;
	};
	EsAchievementsPlaces es_achievements_summary(EsAchievementsSummary sizes);
}

#endif   // ES_RUST_ACHIEVEMENTS_H
