#pragma once
#ifndef ES_APP_VERSUS_VERSUS_OFFER_H
#define ES_APP_VERSUS_VERSUS_OFFER_H

#include <atomic>
#include <memory>

class VersusSearch;
class Window;

enum class VersusReply
{
	None,
	Yes,
	No,
	Late   // written by who waits for the answer
};
using VersusAnswer = std::atomic<VersusReply>;

// Asks the player if they want to play the opponent who was found in the background. Waits for the answer: not for the thread
// of the interface. When they accept, the page that opens goes on with the search.
namespace VersusOffer
{
	void ask(Window* window, const std::shared_ptr<VersusSearch>& search, const std::atomic<bool>& isCancelled);
}

#endif   // ES_APP_VERSUS_VERSUS_OFFER_H
