#pragma once
#ifndef ES_APP_VERSUS_VERSUS_REFEREE_H
#define ES_APP_VERSUS_VERSUS_REFEREE_H

#include "versus/VersusMatch.h"

#include <cstdint>
#include <string>

// Reads the memory of the game during a match, and tells the player who won
namespace VersusReferee
{
	// Before the game. RetroArch answers on "port"; Flycast writes in a folder of "cache". Null when it cannot
	EsVersusWatch* start(const VersusMatch& match, uint16_t port, const std::string& cache);
}   // namespace VersusReferee

#endif   // ES_APP_VERSUS_VERSUS_REFEREE_H
