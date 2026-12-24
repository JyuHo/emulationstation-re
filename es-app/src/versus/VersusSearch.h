#pragma once
#ifndef ES_APP_VERSUS_VERSUS_SEARCH_H
#define ES_APP_VERSUS_VERSUS_SEARCH_H

#include "versus/VersusMatch.h"
#include "versus/VersusProgress.h"
#include "versus/VersusServer.h"

#include <map>
#include <memory>
#include <optional>
#include <string>

class FileData;

// A quick match, from the measure of the connection to the match that is ready to start. Not for the thread of the
// interface. "error" is a text for the player: it stays empty when they gave up.
class VersusSearch
{
  public:
	VersusSearch(std::shared_ptr<const Versus> versus, FileData* game);

	// Everything: when an opponent does not accept, looks for another one
	std::shared_ptr<VersusMatch> run(const VersusProgress& progress, std::string& error);

	// The same, step by step. The game is only read by the first search.
	bool find(const VersusProgress& progress, std::string& error);
	bool accept(const VersusProgress& progress, std::string& error);   // false without an error when the opponent is gone
	std::shared_ptr<VersusMatch> meet(FileData* game, const VersusProgress& progress, std::string& error);

	// Leaves the server
	void leave();

	const std::shared_ptr<const Versus>& versus() const
	{
		return mVersus;
	}

	const VersusOpponent& opponent() const
	{
		return mOpponent;
	}

  private:
	bool measure(std::string& error);
	bool wait(const VersusProgress& progress, std::string& error);

	std::shared_ptr<const Versus> mVersus;
	FileData* mGame;
	std::map<std::string, std::string> mRelays;   // their names and "address|port"
	std::string mRequest;
	std::optional<std::string> mTicket;
	VersusOpponent mOpponent;
};

#endif   // ES_APP_VERSUS_VERSUS_SEARCH_H
