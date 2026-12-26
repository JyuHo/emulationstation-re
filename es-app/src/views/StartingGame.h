#pragma once
#ifndef ES_APP_VIEWS_STARTING_GAME_H
#define ES_APP_VIEWS_STARTING_GAME_H

#include "FileData.h"
#include "math/Vector2f.h"
#include "math/Vector3f.h"

#include <future>

// The game that starts once the view has left, see ViewControllerStage.cpp.
struct StartingGame
{
	FileData* game = nullptr;
	LaunchGameOptions options;
	Vector3f center;   // the middle of its picture in the view, and its size
	Vector2f targetSize;
	std::shared_future<bool> missingBios;   // checked during the transition
	bool isBiosMissing = false;
};

#endif   // ES_APP_VIEWS_STARTING_GAME_H
