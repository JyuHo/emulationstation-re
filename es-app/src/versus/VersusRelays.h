#pragma once
#ifndef ES_APP_VERSUS_VERSUS_RELAYS_H
#define ES_APP_VERSUS_VERSUS_RELAYS_H

#include "es_rust.h"

#include <vector>

// The relays of RetroArch, in several parts of the world: the ping of two players to the same one says how far they are from
// each other. No match goes through them.
namespace VersusRelays
{
	// The ping to each relay that answers. Takes one to two seconds.
	std::vector<EsVersusRelay> measure();
}   // namespace VersusRelays

#endif   // ES_APP_VERSUS_VERSUS_RELAYS_H
