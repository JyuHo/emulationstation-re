#pragma once
#ifndef ES_APP_VERSUS_VERSUS_SEARCH_H
#define ES_APP_VERSUS_VERSUS_SEARCH_H

#include "versus/VersusMatch.h"
#include "versus/VersusProgress.h"
#include "versus/VersusServer.h"

#include <memory>
#include <string>

class FileData;
struct EsVersusSearch;

// A quick match, from the measure of the connection to the match that is ready to start. Not for the thread of the
// interface. "error" is a text for the player: it stays empty when they gave up. The work is in
// rust/es-utils/src/online_play/search.rs.
class VersusSearch
{
  public:
	VersusSearch(std::shared_ptr<const Versus> versus, FileData* game);

	// Everything: when an opponent does not accept, looks for another one
	std::shared_ptr<VersusMatch> run(const VersusProgress& progress, std::string& error);

	// The end of it, for an opponent who was found in the background
	bool accept(const VersusProgress& progress, std::string& error);   // false without an error when the opponent is gone
	std::shared_ptr<VersusMatch> meet(FileData* game, const VersusProgress& progress, std::string& error);

	// Leaves the server
	void leave();

	VersusOpponent opponent() const;   // the last one

	const std::shared_ptr<const Versus>& versus() const
	{
		return mVersus;
	}

	const EsVersusSearch* get() const
	{
		return mSearch.get();
	}

  private:
	std::shared_ptr<const Versus> mVersus;
	std::unique_ptr<EsVersusSearch, void (*)(EsVersusSearch*)> mSearch;
};

#endif   // ES_APP_VERSUS_VERSUS_SEARCH_H
