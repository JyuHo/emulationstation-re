#pragma once
#ifndef ES_APP_VERSUS_VERSUS_GAMES_HOST_H
#define ES_APP_VERSUS_VERSUS_GAMES_HOST_H

// The callbacks that give the systems and files of ES to the rules of the games (es-utils/src/versus_app.rs).

#include "es_rust_versus_app.h"

#include <vector>

class FileData;

struct VersusGamesHostContext
{
	std::vector<FileData*> files;   // of the system last asked
};

// The struct uses the context, which must outlive it.
EsVersusGamesHost versusGamesHost(VersusGamesHostContext& context);

#endif   // ES_APP_VERSUS_VERSUS_GAMES_HOST_H
