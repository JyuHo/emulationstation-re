#pragma once
#ifndef ES_APP_VERSUS_VERSUS_MEETING_H
#define ES_APP_VERSUS_VERSUS_MEETING_H

#include "versus/Versus.h"

#include <memory>
#include <string>

class FileData;
class Window;

namespace VersusMeeting
{
	// Shows that ES waits on the server for who types this code, then starts the game
	void waitForFriend(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const std::string& code);
}   // namespace VersusMeeting

#endif   // ES_APP_VERSUS_VERSUS_MEETING_H
