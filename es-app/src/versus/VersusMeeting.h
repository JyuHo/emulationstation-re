#pragma once
#ifndef ES_APP_VERSUS_VERSUS_MEETING_H
#define ES_APP_VERSUS_VERSUS_MEETING_H

#include "versus/VersusMatch.h"
#include "versus/VersusProgress.h"

#include <memory>
#include <string>

class FileData;

// Once the server has found an opponent: the match of two friends, without a code to type. "error" is a text for the player.
namespace VersusMeeting
{
	std::shared_ptr<VersusMatch> host(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, const std::string& relay, std::string& error);

	// Waits until the game of the host is in the lobby. Null without an error when the player gave up.
	std::shared_ptr<VersusMatch> join(const std::shared_ptr<const Versus>& versus, const VersusCode& code, const VersusProgress& progress, std::string& error);
}   // namespace VersusMeeting

#endif   // ES_APP_VERSUS_VERSUS_MEETING_H
