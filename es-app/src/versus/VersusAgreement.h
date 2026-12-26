#pragma once
#ifndef ES_APP_VERSUS_VERSUS_AGREEMENT_H
#define ES_APP_VERSUS_VERSUS_AGREEMENT_H

#include "versus/VersusMatch.h"
#include "versus/VersusProgress.h"

#include <chrono>
#include <memory>
#include <string>

class FileData;

// Before a match of Flycast: both ES meet on the server, check that they have the same files, and start the game together.
// These functions wait. They give null without an error when the player gave up.
namespace VersusAgreement
{
	std::shared_ptr<VersusMatch> host(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, std::chrono::seconds patience,
	    const VersusProgress& progress, std::string& error);

	// The host says what the game is. Null without an error, too, when there is no host.
	std::shared_ptr<VersusMatch> join(const VersusCode& code, std::chrono::seconds patience, const VersusProgress& progress, FileData*& game, std::string& error);
}   // namespace VersusAgreement

#endif   // ES_APP_VERSUS_VERSUS_AGREEMENT_H
