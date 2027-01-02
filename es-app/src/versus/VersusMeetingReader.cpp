#include "versus/VersusMeetingReader.h"

#include "es_rust_online_play.h"
#include "es_rust_versus_app.h"
#include "utils/RustText.h"

using Utils::RustText::text;

void VersusMeetingReader::read(void* out, const EsVersusMeeting* meeting) noexcept
{
	VersusJoin& join = *static_cast<VersusJoin*>(out);
	join.game = static_cast<FileData*>(meeting->game);
	join.error = text(meeting->error);
	join.question = text(meeting->question);
	if (meeting->match == nullptr)
		return;

	join.match = std::make_shared<VersusMatch>();
	VersusMatch& match = *join.match;
	match.tunnel.reset(meeting->match, es_versus_close_match);
	if (meeting->versus != nullptr)
		match.versus = std::make_shared<const Versus>(meeting->versus);
	match.nickname = text(meeting->nickname);
	match.password = text(meeting->password);
	match.ticket = text(meeting->ticket);
	match.ping = meeting->ping;
	match.bridgePort = meeting->port;
	if (meeting->roomPort != 0 && match.versus != nullptr)
		match.room = VersusRoom{ "", match.versus->id, text(es_versus_host_room_address()), meeting->roomPort };
}

std::shared_ptr<VersusMatch> VersusMeetingReader::take(const VersusJoin& join, const std::shared_ptr<const Versus>& versus, std::string& error)
{
	error = join.error;
	if (join.match != nullptr && join.match->versus == nullptr)
		join.match->versus = versus;
	return join.match;
}
