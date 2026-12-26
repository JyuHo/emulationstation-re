#pragma once
#ifndef ES_RUST_TILE_H
#define ES_RUST_TILE_H

// Part of es_rust.h: a tile of a grid of games (es-utils/src/tile_widget.rs).

#include "es_rust_component.h"

#include <cstdint>

extern "C"
{
	// How a picture takes the size that is asked
	enum EsTileFit : uint8_t
	{
		ES_TILE_INSIDE,    // the largest that goes in it, with its shape
		ES_TILE_COVER,     // the smallest that covers it, with its shape
		ES_TILE_STRETCH,   // its shape changes
		ES_TILE_OTHER      // asked by a theme, but unknown
	};
	enum EsTileKind : uint8_t
	{
		ES_TILE_DEFAULT,
		ES_TILE_SELECTED,
		ES_TILE_VIDEO,   // selected, once its video plays
		ES_TILE_KINDS
	};
	enum EsTilePart : uint8_t
	{
		ES_TILE_PICTURE,
		ES_TILE_MARQUEE,
		ES_TILE_FAVORITE,
		ES_TILE_CHEEVOS,
		ES_TILE_OVERLAY,
		ES_TILE_PICTURES
	};

	struct EsTilePictureLook
	{
		float place[2];
		float size[2];
		float origin[2];
		float reflection[2];
		uint32_t color;
		uint32_t colorEnd;
		float roundCorners;
		EsTileFit fit;
		bool isThere;   // the theme has this picture
	};
	struct EsTileLabelLook
	{
		float place[2];   // less than 0 to put it under the picture
		float size[2];
		uint32_t color;
		uint32_t backColor;
		uint32_t glowColor;
		float glowSize;
		float fontSize;   // as a part of the screen
		bool autoScroll;
		bool isThere;
		bool isVisible;
	};
	struct EsTileLook
	{
		float size[2];
		float padding[4];   // left, top, right, bottom
		EsTileLabelLook label;
		EsTilePictureLook pictures[ES_TILE_PICTURES];   // as EsTilePart
		bool isAroundPicture;                           // the background
	};
	struct EsTileOptions
	{
		EsTileLook looks[ES_TILE_KINDS];
		bool isLabelMerged;      // the label is over the picture
		bool isDefaultPicture;   // the game has no picture: a drawing takes its place
		bool hasTemplate;        // the theme draws the tile with its own components
	};
	struct EsTileVideo
	{
		bool isThere;
		bool isPlaying;
		bool isFading;
		float fade;        // it appears, from 0 to 1
		bool isAnimated;   // the player wants animations
	};
	struct EsTilePlaces
	{
		float place[2];   // of the picture
		float size[2];
		float labelHeight;
		float labelRoom;   // what the label takes under the picture
		float bottom;      // under the picture, with the label
	};
	// The look of a tile at a time
	struct EsTileCurrent
	{
		EsTileLook look;
		EsTilePlaces places;
		EsTileKind kind;                        // the look that has what is not a number: the background, the font
		EsTileKind shaders[ES_TILE_PICTURES];   // the ones that have the shaders of the pictures
	};

	EsTileOptions* es_tile_init(EsComponent* component);               // makes a tile of it. They do not move as long as it is there
	void es_tile_reset(EsComponent* tile, const float size[2]);        // the looks before those of the theme. size: of a tile that is not selected
	void es_tile_watch(EsComponent* tile, const EsTileVideo* video);   // before the other functions, when it may have changed

	bool es_tile_is_selected(EsComponent* tile);
	void es_tile_select(EsComponent* tile, bool isSelected, const float* start);   // start: where the background comes from, or null
	bool es_tile_set_zoom(EsComponent* tile, float zoom);                          // how much it is selected, from 0 to 1. Returns whether it changes
	bool es_tile_go(EsComponent* tile, float time);                                // at a time from 0 to 1 of the selection, or of its end

	EsTileFit es_tile_fit(EsComponent* tile);                                       // of the picture, whatever the animations
	const EsTileCurrent* es_tile_update(EsComponent* tile);                         // finds the look at this time. Valid until the next one
	void es_tile_set_picture(EsComponent* tile, const float area[4]);               // when the picture has found its own size: its left, its top and its size
	const EsTilePlaces* es_tile_places(EsComponent* tile);                          // those of the last look, with the size that the picture has found
	bool es_tile_label(EsComponent* tile, const float picture[4], float out[4]);    // its place then its size. picture: the middle of the picture, then its size. false without label
	void es_tile_video(EsComponent* tile, float out[4]);                            // its middle then its size
	uint8_t es_tile_background(EsComponent* tile, bool hasPicture, float out[4]);   // its place then its size. Returns its opacity
	bool es_tile_end_picture(EsComponent* tile, bool hasLabel);                     // whether the part of the screen where the picture is ends now. hasLabel: the label is drawn
}

#endif   // ES_RUST_TILE_H
