#pragma once
#ifndef ES_RUST_GAME_DETAILS_H
#define ES_RUST_GAME_DETAILS_H

// The part of es_rust.h for what the views show about the selected game (es-utils/src/game_details.rs).

#include "es_rust_text.h"

// What a badge tells
enum class EsGameFact : uint8_t
{
	KidGame,
	GunGame,
	WheelGame,
	TrackballGame,
	SpinnerGame,
	Achievements,
	Netplay,
	Favorite,
	Hidden,
	Manual,
	Map,
	SaveStates,
};

enum class EsGameAnswer : uint8_t
{
	None,   // neither badge is shown
	No,
	Yes,
};

enum class EsGameMainPicture : uint8_t
{
	Image,
	Thumbnail,
	ImageOrThumbnail,
};

extern "C"
{
	// A picture that a theme can show when a fact is true, or when it is not
	struct EsGameBadge
	{
		EsText name;   // in the themes. Always valid
		EsGameFact fact;
		bool when;
	};
	bool es_game_badge(size_t index, EsGameBadge* out);   // false after the last one. In the order in which they are drawn
	bool es_game_badge_is_visible(bool when, EsGameAnswer answer);
	// The achievements or the netplay. hasSeveral: the list has the games of several systems
	EsGameAnswer es_game_service(bool isOn, bool isSupported, bool hasSeveral, bool has);

	struct EsGamePicture
	{
		EsText name;      // in the themes. Always valid
		uint8_t ids[3];   // the MetaDataId to try
		size_t count;
	};
	bool es_game_picture(size_t index, EsGamePicture* out);   // false after the last one
	EsGameMainPicture es_game_main_picture(bool isVideoView, bool showsThumbnail);

	void es_folder_games(EsTexts names, void* out, EsAppend append);                                 // the first ones, one by line
	void es_game_extras_files(EsText folder, EsText stem, EsText crc, void* out, EsAppend add);   // where the part of the theme for one game can be

	void es_game_label_places(const float* screen, const float* heights, float (*places)[2], size_t count);
	float es_game_value_width(const float* screen, float labelWidth);
}

#endif   // ES_RUST_GAME_DETAILS_H
