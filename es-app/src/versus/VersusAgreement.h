#pragma once
#ifndef ES_APP_VERSUS_VERSUS_AGREEMENT_H
#define ES_APP_VERSUS_VERSUS_AGREEMENT_H

#include "versus/VersusJoin.h"
#include "versus/VersusMatch.h"
#include "versus/VersusProgress.h"

#include <chrono>
#include <memory>
#include <string>

class FileData;

// Before a match on the internet: both ES meet on the server, check that they have the same files, and start the game together.
// These functions wait. They give no match and no error when the player gave up.
namespace VersusAgreement
{
	std::shared_ptr<VersusMatch> host(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, std::chrono::seconds patience,
	    const VersusProgress& progress, std::string& error);

	// No match and no error, too, when there is no host. The host waits until "accept".
	VersusJoin join(const VersusCode& code, std::chrono::seconds patience, const VersusProgress& progress);

	// Tells the host that both games can start
	void accept(const VersusMatch& match);
}   // namespace VersusAgreement

#endif   // ES_APP_VERSUS_VERSUS_AGREEMENT_H
