#pragma once
#ifndef ES_APP_VERSUS_VERSUS_GAMES_FILES_H
#define ES_APP_VERSUS_VERSUS_GAMES_FILES_H

// Reads the .json definitions of a folder of Versus, in their order.

#include "versus/Versus.h"

#include <memory>
#include <string>
#include <vector>

std::vector<std::shared_ptr<const Versus>> readVersusDefinitions(const std::string& folder);

#endif   // ES_APP_VERSUS_VERSUS_GAMES_FILES_H
