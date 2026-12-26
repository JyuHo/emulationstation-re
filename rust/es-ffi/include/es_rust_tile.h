#pragma once
#ifndef ES_RUST_TILE_H
#define ES_RUST_TILE_H

// Part of es_rust.h: a tile of a grid of games (es-utils/src/grid_tile.rs).

#include <cstddef>
#include <cstdint>

// What the background of a tile goes around
enum class EsTileAround : uint8_t
{
	Tile,
	TileWithoutLabel,
	Picture,
};

extern "C"
{
	struct EsTile
	{
		float size[2];
		float padding[4];    // left, top, right, bottom
		float label;         // as a part of the height of the tile
		bool isLabelApart;   // under the picture, not over it
		bool isDefaultPicture;
	};
	struct EsTilePlaces
	{
		float place[2];   // of the picture
		float size[2];
		float labelHeight;
		float labelRoom;   // what the label takes under the picture
		float bottom;      // under the picture, with the label
	};
	EsTilePlaces es_tile_places(const EsTile* tile);
	// Writes the place then the size. "padding": left and top, of a selected tile
	void es_tile_background(const float* tile, const EsTilePlaces* places, float top, const float* padding, EsTileAround around, float* out);
	// The background goes from the tile that was selected to the new one. "part": from 0 to 1
	void es_tile_slide(const float* start, const float* tile, float part, float* background);
	void es_tile_mix(float* from, const float* to, size_t count, float part);   // "from" becomes the result
}

#endif   // ES_RUST_TILE_H
