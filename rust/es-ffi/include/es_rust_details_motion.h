#pragma once
#ifndef ES_RUST_DETAILS_MOTION_H
#define ES_RUST_DETAILS_MOTION_H

// The part of es_rust.h for the way the details of a game come and go (es-utils/src/details_motion.rs).

#include <cstddef>
#include <cstdint>

// The storyboards of the themes for the details
enum class EsStory : uint8_t
{
	None,
	Activate,
	ActivateNext,
	ActivatePrevious,
	Deactivate,
	DeactivateNext,
	DeactivatePrevious,
	Open,
	Unnamed,   // the one that a theme gives without a name
};

// How a component comes or goes
enum class EsDetailsMotion : uint8_t
{
	Fade,
	Story,   // its storyboard hides it
	Hide,    // at once
};

// What the selection of a game does
enum class EsDetailsSelected : uint8_t
{
	Update,    // the same details show another game
	Keep,      // the game is already there
	Replace,   // other details come while these ones go
};

extern "C"
{
	// Those that a component has
	struct EsStories
	{
		bool activate;
		bool activateNext;
		bool activatePrevious;
		bool deactivate;
		bool deactivateNext;
		bool deactivatePrevious;
		bool open;
		bool unnamed;
		bool isUnnamedChosen;   // it is already the one of the component
	};
	struct EsDetailsChange
	{
		bool startsStories;   // those of the new game
		bool clears;          // all is hidden at once
		bool moves;           // the details come or go
	};

	bool es_details_has_activation(const EsStories* stories);
	// by: the rows between this game and the last one, 0 when the list did not move
	EsStory es_details_story(const EsStories* stories, bool comes, int32_t by);
	// isOnlyMedia: the game is the same, one of its pictures changed
	EsDetailsChange es_details_change(bool isShown, bool hasGame, bool isClearing, bool isOnlyMedia);
	// isReplaced: the details of another game are already there
	EsDetailsMotion es_details_motion(const EsStories* stories, bool comes, bool isReplaced);
	int32_t es_details_fade_time(bool comes, bool isReplaced);   // in milliseconds
	// hasActivation: a storyboard shows the details when the list moves
	EsDetailsSelected es_details_select(bool hasActivation, bool hasGame, int32_t by, bool isSame);
	bool es_details_is_over(bool isMoving, size_t newer);   // the details of an old game. newer: how many went after these ones
}

#endif   // ES_RUST_DETAILS_MOTION_H
