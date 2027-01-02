#pragma once
#ifndef ES_APP_VERSUS_VERSUS_PROGRAM_H
#define ES_APP_VERSUS_VERSUS_PROGRAM_H

#include "versus/Versus.h"

#include <string>

// What runs a game: a core of RetroArch, or Flycast. Both players need the same file.
namespace VersusProgram
{
	// Nothing when it is not installed
	std::string find(const Versus& versus);

	// For the player
	std::string notInstalled(const Versus& versus);
}   // namespace VersusProgram

#endif   // ES_APP_VERSUS_VERSUS_PROGRAM_H
