#pragma once
#ifndef ES_APP_VERSUS_VERSUS_CARTRIDGES_H
#define ES_APP_VERSUS_VERSUS_CARTRIDGES_H

#include "versus/Versus.h"

class FileData;

// The games of the consoles: ES knows them by their content, since the players do not give them the same name
namespace VersusCartridges
{
	// The right file or, without it, another version of the game, that looks like it by its name. Null when there is none
	FileData* find(const Versus& versus);
}   // namespace VersusCartridges

#endif   // ES_APP_VERSUS_VERSUS_CARTRIDGES_H
