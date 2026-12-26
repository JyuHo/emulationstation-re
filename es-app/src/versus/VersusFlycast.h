#pragma once
#ifndef ES_APP_VERSUS_VERSUS_FLYCAST_H
#define ES_APP_VERSUS_VERSUS_FLYCAST_H

#include "versus/VersusMatch.h"
#include "versus/VersusProgress.h"

#include <memory>
#include <string>

class FileData;
class Window;

// The three ways to a match of Flycast, whose players always wait for each other on the server
namespace VersusFlycast
{
	// Once the server has found an opponent
	std::shared_ptr<VersusMatch> meet(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, bool isHost, const VersusProgress& progress,
	    std::string& error);

	// Shows that ES waits for who types this code, then starts the game
	void waitForFriend(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const std::string& code);

	// "error" does not change when nobody waits with this code
	std::shared_ptr<VersusMatch> joinFriend(const VersusCode& code, FileData*& game, std::string& error);
}   // namespace VersusFlycast

#endif   // ES_APP_VERSUS_VERSUS_FLYCAST_H
