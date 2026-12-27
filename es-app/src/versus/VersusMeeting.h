#pragma once
#ifndef ES_APP_VERSUS_VERSUS_MEETING_H
#define ES_APP_VERSUS_VERSUS_MEETING_H

#include "versus/VersusMatch.h"
#include "versus/VersusProgress.h"

#include <memory>
#include <string>

class FileData;
class Window;

// The ways to a match on the internet, whose players always wait for each other on the server
namespace VersusMeeting
{
	// Once the server has found an opponent
	std::shared_ptr<VersusMatch> meet(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, bool isHost, const VersusProgress& progress,
	    std::string& error);

	// Shows that ES waits for who types this code, then starts the game
	void waitForFriend(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const std::string& code);
}   // namespace VersusMeeting

#endif   // ES_APP_VERSUS_VERSUS_MEETING_H
