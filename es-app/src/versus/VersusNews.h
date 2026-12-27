#pragma once
#ifndef ES_APP_VERSUS_VERSUS_NEWS_H
#define ES_APP_VERSUS_VERSUS_NEWS_H

#include "es_rust.h"

#include <string>

class Window;

// Tells the server what happens in a match, in the background: it counts for the ranking when both players say the same.
// One match at a time.
namespace VersusNews
{
	// "ticket" is the one of the search. "watch" stays valid until leave()
	void start(Window* window, const std::string& ticket, const EsVersusWatch* watch);

	// The emulator is closed. The player is told later what it changed: the other one may still have something to say
	void leave();

	// When ES closes
	void stop();
}   // namespace VersusNews

#endif   // ES_APP_VERSUS_VERSUS_NEWS_H
