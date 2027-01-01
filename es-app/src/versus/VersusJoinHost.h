#pragma once
#ifndef ES_APP_VERSUS_VERSUS_JOIN_HOST_H
#define ES_APP_VERSUS_VERSUS_JOIN_HOST_H

// What the rules of joining a match ask to C++: the advice of the files and the prints of the game and
// the core (es-utils/src/versus_app.rs).

#include "es_rust_versus_app.h"

class FileData;
class Versus;
class VersusFiles;

struct VersusJoinHostContext
{
	const Versus& versus;
	FileData* game;
	const VersusFiles* files;
};

// The struct uses the context, which must outlive it.
EsVersusJoinHost versusJoinHost(VersusJoinHostContext& context);

#endif   // ES_APP_VERSUS_VERSUS_JOIN_HOST_H
