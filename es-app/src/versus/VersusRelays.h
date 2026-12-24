#pragma once
#ifndef ES_APP_VERSUS_VERSUS_RELAYS_H
#define ES_APP_VERSUS_VERSUS_RELAYS_H

#include "es_rust.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

// The relays of RetroArch: both players connect to one, so that nobody has to open a port. Waits for the answers.
namespace VersusRelays
{
	// The relay that the player chose, or an empty text without one. RetroArch can ask by itself, but it often fails, and
	// then it opens a port of the router without a word. Waits, and says why in "error" when it gives nothing.
	std::optional<std::string> findChosen(std::string& error);

	// Every relay of RetroArch: its name and "address|port". Stops when the lobby does not answer: neither will it for
	// the others.
	std::map<std::string, std::string> findAll(std::string& error);

	// The ping to each relay that answers. Uses the texts of "relays".
	std::vector<EsVersusRelay> measure(const std::map<std::string, std::string>& relays);
}   // namespace VersusRelays

#endif   // ES_APP_VERSUS_VERSUS_RELAYS_H
