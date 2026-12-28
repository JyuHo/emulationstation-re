#pragma once
#ifndef ES_APP_GAMES_FOLDER_H
#define ES_APP_GAMES_FOLDER_H

#include "es_rust_games_folder.h"
#include <string>

// The files of ES keep ~/ROMs and ./ROMs for the folder of the games, even when the player chose another one.
namespace GamesFolder
{
	EsGamePlaces places();
	std::string ofSystem(const std::string& written);   // in es_systems.cfg
	std::string gameOfLine(const std::string& line);    // of a collection
	std::string lineOfGame(const std::string& path);
	// The lines to write in the file of a collection: the games whose folder is absent stay in it
	std::string keepLost(const std::string& file, const std::string& lines);
}   // namespace GamesFolder

#endif   // ES_APP_GAMES_FOLDER_H
