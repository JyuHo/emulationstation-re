#pragma once
#ifndef ES_APP_VERSUS_VERSUS_FILES_H
#define ES_APP_VERSUS_VERSUS_FILES_H

#include "es_rust.h"
#include "versus/Versus.h"

#include <string>
#include <vector>

class FileData;

// Does the player have what a game needs? Said before a search, that would never find somebody with the same files.
class VersusFiles
{
  public:
	// "game" is null when the player does not have it. Reads the list of the archive, not its content
	static VersusFiles check(const Versus& versus, FileData* game);

	bool isRight() const
	{
		return mHasGame && mState == EsVersusFiles::Right;
	}

	// Another version: it may still work with a friend who has the same one
	bool isDifferent() const
	{
		return mHasGame && mState == EsVersusFiles::Different;
	}

	std::string summary() const;   // a few words, when it is not right
	std::string advice() const;    // what to do then

  private:
	std::string absentFiles() const;

	bool mHasGame = false;
	EsVersusFiles mState = EsVersusFiles::Right;
	std::string mFile;   // of the game
	std::string mBios;
	std::string mCore;
	std::string mCartridge;   // the game of a console
	std::vector<std::string> mAbsent;
};

#endif   // ES_APP_VERSUS_VERSUS_FILES_H
