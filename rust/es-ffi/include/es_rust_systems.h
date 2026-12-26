#pragma once
#ifndef ES_RUST_SYSTEMS_H
#define ES_RUST_SYSTEMS_H

// The part of es_rust.h for the view of the systems (es-utils/src/system_stage.rs and system_extras.rs): the move from a
// system to another, the information about it, and what is drawn. The extras are the pictures and texts of a system.

#include "es_rust_list.h"
#include "es_rust_text.h"

enum class EsExtraKind : uint8_t
{
	Other,
	Picture,   // or a video
	Text,
};

enum class EsSystemsStepKind : uint8_t
{
	Clip,        // only the area is drawn until EndOfClip
	EndOfClip,
	Extra,
	Backgrounds,   // the pictures that are the same for all the systems
	Carousel,
	Information,
};

extern "C"
{
	struct EsSystemStage;

	// Where the view is. The places can be between two systems
	struct EsSystemsSeen
	{
		float carousel;
		float extras;
		float fade;       // how much the extras of the last system are still there, from 1 to 0
		float shift;      // how far the new extras still are from their place, from 1 to 0
		int32_t fading;   // the system whose extras fade, or -1
	};

	struct EsSystemsSelection
	{
		int32_t cursor;
		int32_t count;
		float time;              // of a move, for the theme
		float informationWait;   // before it comes back
		EsSystemsTransition transition;
		bool movesCarousel;
		uint8_t informationOpacity;
		bool hasStoryboard;   // the theme shows the information by itself
	};
	struct EsSystemsChange
	{
		bool isMoving;        // the view is not on this system yet
		bool isNew;           // the system is not the last one
		bool isInterrupted;   // the move before this one was not over
		int32_t last;
	};
	struct EsSystemsUpdate
	{
		uint8_t informationOpacity;
		bool hasInformationOpacity;
		bool isInformationGone;   // its text can change
		bool isArrived;           // only the extras of the selected system are still seen
	};

	EsSystemStage* es_systems_new();
	void es_systems_free(EsSystemStage* stage);
	const EsSystemsSeen* es_systems_seen(const EsSystemStage* stage);   // valid as long as the stage
	void es_systems_forget(EsSystemStage* stage);                       // the next selection is a new one, even if it is the same system
	bool es_systems_is_forgotten(const EsSystemStage* stage);           // until this selection
	EsSystemsChange es_systems_select(EsSystemStage* stage, const EsSystemsSelection* selection);
	EsSystemsUpdate es_systems_update(EsSystemStage* stage, int32_t time);
	EsSystemsUpdate es_systems_finish(EsSystemStage* stage);   // at once at the end of the move

	size_t es_systems_visible(const EsSystemStage* stage, int32_t cursor, int32_t count, int32_t out[4]);   // the systems whose extras can be seen
	void es_systems_neighbours(int32_t cursor, int32_t count, int32_t out[5], bool isNext[5]);              // the closest ones last
	size_t es_systems_to_group(EsTexts groups, size_t cursor, bool isForward);                              // groups: the one of each system

	struct EsExtra
	{
		EsText value;   // the path of a picture, or a text. Only read during a fade, as the kind, isBackground and isWall
		float layer;
		EsExtraKind kind;
		bool isStatic;
		bool isBackground;
		bool isWall;   // a small picture that is repeated over the whole screen
	};
	struct EsExtras
	{
		const EsExtra* items;
		size_t count;
	};
	struct EsSystemExtras
	{
		int32_t system;
		EsExtras extras;
	};
	struct EsSystemsExtras
	{
		const EsSystemExtras* items;
		size_t count;
	};

	struct EsSystemsScene
	{
		float place[16];   // the numbers of a Transform4x4f
		float size[2];
		int32_t screen[2];
		int32_t cursor;
		int32_t count;
		float carouselLayer;
		float informationLayer;
		bool isHorizontal;
		bool isShown;   // without it, only the selected system is drawn
	};
	struct EsSystemsStep
	{
		float place[16];
		int32_t area[4];   // left, top, width and height
		size_t system;
		size_t extra;      // of this system
		float opacity;     // the part of its own one that the extra keeps
		EsSystemsStepKind kind;
	};
	// Gives what is drawn, in its order. "systems": those of es_systems_visible
	void es_systems_draw(const EsSystemStage* stage, const EsSystemsScene* scene, EsSystemsExtras systems,
	    bool (*isSeen)(const float* place, const float* size), void* out, void (*add)(void* out, const EsSystemsStep* step));
}

#endif   // ES_RUST_SYSTEMS_H
