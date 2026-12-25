#pragma once
#ifndef ES_APP_VERSUS_VERSUS_GAMES_H
#define ES_APP_VERSUS_VERSUS_GAMES_H

#include "es_rust.h"
#include "versus/Versus.h"

#include <memory>
#include <string>
#include <vector>

class FileData;

// The games that ES can play between two players, and what this computer has of them
namespace VersusGames
{
	std::vector<std::shared_ptr<const Versus>> load();

	// The game of the player, or null when they do not have it
	FileData* findGame(const Versus& versus);

	// The same with the name of the file, for a match to join. "game" is then the one of the player, or null
	std::shared_ptr<const Versus> find(const std::string& file, FileData*& game);

	// Reads both files. False when the core is not installed, or when one cannot be read
	bool readPrints(const Versus& versus, FileData* game, EsVersusPrints& prints);

	// The name of the host in the lobby, that has a part of the code and the prints
	std::string hostName(const VersusCode& code, const EsVersusPrints& prints);

	std::string playerName();

	// What to send to the server to look for an opponent. Reads both files; empty when one cannot be read.
	std::string searchRequest(const Versus& versus, FileData* game, const std::vector<EsVersusRelay>& relays);
}   // namespace VersusGames

#endif   // ES_APP_VERSUS_VERSUS_GAMES_H
