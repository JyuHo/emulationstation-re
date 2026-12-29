#pragma once
#ifndef ES_RUST_GAME_MEDIAS_H
#define ES_RUST_GAME_MEDIAS_H

// The pictures and the videos of a game (es-utils/src/game_medias.rs).

#include "es_rust_text.h"

extern "C"
{
	// The file of the folders "images" and "videos" of the system that goes with this game, if there is one. `kind`: "image", "thumb",
	// "marquee", "video", or nothing for the picture that only has the name of the game
	void es_game_media_beside(EsText folder, EsText name, EsText kind, bool useCache, void* out, EsAppend append);

	// The file of the game is a picture that shows it
	bool es_game_is_own_picture(EsText game, bool isPico8);

	enum EsViewed : uint8_t
	{
		ES_VIEWED_ITSELF,
		ES_VIEWED_BOOK,   // the picture of ES for a book it cannot draw
		ES_VIEWED_SONG   // the picture of ES for a song
	};
	// What stands for a file of the image viewer
	EsViewed es_game_viewed(EsText file, bool drawsBooks);

	void es_game_media_pictures(EsTexts files, bool useCache, void* out, EsAppend add);   // the pictures that are there, among these files
	bool es_game_has_other_media(EsTexts files, bool useCache);   // one of them is there, and is not a picture
}

#endif   // ES_RUST_GAME_MEDIAS_H
