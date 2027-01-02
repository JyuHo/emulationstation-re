#pragma once
#ifndef ES_APP_VERSUS_VERSUS_MEETING_READER_H
#define ES_APP_VERSUS_VERSUS_MEETING_READER_H

#include "versus/VersusJoin.h"

#include <memory>
#include <string>

struct EsVersusMeeting;

// What both players agreed on, as Rust gives it
namespace VersusMeetingReader
{
	// EsSetVersusMeeting, for a VersusJoin
	void read(void* out, const EsVersusMeeting* meeting) noexcept;

	// The match, for a game that this player chose
	std::shared_ptr<VersusMatch> take(const VersusJoin& join, const std::shared_ptr<const Versus>& versus, std::string& error);
}   // namespace VersusMeetingReader

#endif   // ES_APP_VERSUS_VERSUS_MEETING_READER_H
