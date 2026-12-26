#pragma once
#ifndef ES_RUST_PICTURE_H
#define ES_RUST_PICTURE_H

// The pictures of the themes and the menus, that are written in Rust (es-utils/src/picture.rs)

#include "es_rust.h"
#include "es_rust_widget.h"

extern "C"
{
	// What is asked for a picture. After a change, call what follows for its size, its colors or its corners
	struct EsPictureOptions
	{
		float target[2];       // the size that was asked. 0 for a side that follows the other one
		float reflection[2];   // how far it is seen, at its top and at its bottom
		uint32_t color;
		uint32_t colorEnd;
		float roundCorners;   // below 1, it is a part of the longest side
		float saturation;
		int8_t horizontal;   // -1 for the start of the target, 0 for the middle and 1 for the end
		int8_t vertical;
		bool isMax;   // whole inside the target
		bool isMin;   // covers the target, and is cut
		bool flipsX;
		bool flipsY;
		bool isColorHorizontal;
		bool reflectsOnFrame;   // the reflection starts at the end of the target
		bool fades;             // it appears little by little
		bool isLoadedFirst;     // it is always loaded before it is drawn
		bool hasShader;
		bool isAlwaysDrawn;   // even out of the screen
		bool hasTexture;
	};

	// Makes a picture of a component. The options are valid as long as the component is
	EsPictureOptions* es_picture_init(EsComponent* component, bool isLoadedFirst);
	void es_picture_resize(EsComponent* picture, const float texture[2], bool isTiled);
	void es_picture_update_corners(EsComponent* picture, const float texture[2], bool isTiled, bool isDrawing);
	void es_picture_update_colors(EsComponent* picture);
	void es_picture_update_cut(EsComponent* picture, bool isInShader);   // its round corners. Whether its shader makes them
	void es_picture_shown_size(EsComponent* picture, float out[2]);
	// The size to load it at. False for its own size
	bool es_picture_loaded_size(EsComponent* picture, const float screen[2], EsPictureLimit* limit);
}

#endif   // ES_RUST_PICTURE_H
