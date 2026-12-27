#pragma once
#ifndef ES_APP_VERSUS_VERSUS_RELAYS_H
#define ES_APP_VERSUS_VERSUS_RELAYS_H

#include "es_rust.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

// The relays of RetroArch, in several parts of the world: the ping of two players to the same one says how far they are from
// each other. No match goes through them. Waits for the answers.
namespace VersusRelays
{
	// Every relay of RetroArch: its name and "address|port". Stops when the lobby does not answer: neither will it for
	// the others.
	std::map<std::string, std::string> findAll(std::string& error);

	// The ping to each relay that answers. Uses the texts of "relays".
	std::vector<EsVersusRelay> measure(const std::map<std::string, std::string>& relays);
}   // namespace VersusRelays

#endif   // ES_APP_VERSUS_VERSUS_RELAYS_H
