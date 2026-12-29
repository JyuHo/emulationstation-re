#pragma once
#ifndef ES_RUST_FILM_H
#define ES_RUST_FILM_H

// The picture of the videos, that is written in Rust (es-utils/src/film.rs)

#include "es_rust.h"
#include "es_rust_video.h"
#include "es_rust_widget.h"

extern "C"
{
	enum EsFilmEffect : uint8_t
	{
		ES_FILM_NO_EFFECT,
		ES_FILM_BUMP,
		ES_FILM_SIZE,
		ES_FILM_SLIDE_RIGHT
	};

	// What is asked for a video. After a change, call what follows for its size or its corners
	struct EsFilmOptions
	{
		EsPlayback playback;
		float target[2];   // the size that was asked. 0 for a side that follows the other one
		uint32_t color;
		float roundCorners;   // below 1, it is a part of the longest side
		float saturation;
		EsFilmEffect effect;   // how it appears
		bool isMax;            // whole inside the target
		bool isMin;            // covers the target, and is cut
		bool hasEffect;
		bool hasOwnOpacity;   // a storyboard changes it
	};

	// Makes a video of a component. The options are valid as long as the component is
	EsFilmOptions* es_film_init(EsComponent* component);
	void es_film_set_texture(EsComponent* film, const EsTexture* texture);   // null: it has none
	void es_film_resize(EsComponent* film, const float video[2]);
	void es_film_update_corners(EsComponent* film, const float texture[2]);
	void es_film_update_cut(EsComponent* film, bool isInShader);   // its round corners. Whether its shader makes them
	void es_film_shown_size(EsComponent* film, float out[2]);
	bool es_film_is_seen(EsComponent* film, const float place[16], const EsWidgetCanvas* canvas);   // its next picture is needed
	bool es_film_draw(EsComponent* film, const float parent[16], const EsWidgetCanvas* canvas);     // false if there is no picture
}

#endif   // ES_RUST_FILM_H
