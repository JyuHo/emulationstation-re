#pragma once
#ifndef ES_RUST_STAGE_H
#define ES_RUST_STAGE_H

// The part of es_rust.h for the stage of the views (es-utils/src/view_stage.rs): the camera that goes from one view to
// another, the fade between them and the zoom on a game when it starts. See views/ViewControllerStage.cpp.

#include "es_rust_text.h"
#include "es_rust_views.h"

extern "C"
{
	struct EsStage;
	struct EsStageSeen
	{
		float camera[16];   // the numbers of a Transform4x4f
		float fade;         // from 0 to 1, when nothing can be seen anymore
		bool isMoving;      // the camera goes to a view, or to a game that starts
		bool isLocked;      // from the start of a game until the view is back
	};

	enum EsLaunchStyle : uint8_t
	{
		ES_LAUNCH_FADE,
		ES_LAUNCH_FAST_FADE,
		ES_LAUNCH_SLIDE,
		ES_LAUNCH_FAST_SLIDE,
		ES_LAUNCH_INSTANT
	};
	struct EsStageLaunch
	{
		float view[3];     // the place of its view
		float center[3];   // the middle of its picture in the view
		float size[2];     // of the picture, 0 if it is not known
		float screen[2];
		EsLaunchStyle style;
	};

	enum EsStageEvent : uint8_t
	{
		ES_STAGE_NOTHING,
		ES_STAGE_ARRIVED,   // the new view is there: the help is its own
		ES_STAGE_READY,     // the view has left: the game can start, then es_stage_come_back
		ES_STAGE_BACK       // the view is back after the game, and the help is its own
	};

	EsStage* es_stage_new();
	void es_stage_free(EsStage* stage);
	const EsStageSeen* es_stage_seen(const EsStage* stage);   // valid as long as the stage

	void es_stage_put(EsStage* stage, float x);      // in front of the view that is there, at once
	void es_stage_follow(EsStage* stage, float by);   // the views moved together: what is seen stays the same
	void es_stage_stop(EsStage* stage);               // stays where it is
	bool es_stage_go(EsStage* stage, const float* to, EsViewTransition transition);   // to the 3 numbers of a place. True if the help has to change now

	EsLaunchStyle es_launch_style(EsText ofGames, EsText ofLists, bool isInstant);
	bool es_stage_launch(EsStage* stage, const EsStageLaunch* launch);   // true if the picture of the game is shown until it is there
	void es_stage_come_back(EsStage* stage, bool isAfterGame);

	EsStageEvent es_stage_update(EsStage* stage, int32_t time, const float* screen);
	uint8_t es_stage_help_opacity(const EsStage* stage);
	bool es_stage_shows(const float* camera, const float* place, const float* size, const float* screen);   // whether a view is in front of the camera
}

#endif   // ES_RUST_STAGE_H
