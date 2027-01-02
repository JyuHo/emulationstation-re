#include "versus/VersusReferee.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::view;

EsVersusWatch* VersusReferee::start(const VersusMatch& match, uint16_t port, const std::string& cache)
{
	const std::string started = _("The match starts. Good luck!");
	const std::string won = _("You win this match!");
	const std::string lost = _("You lose this match");
	const std::string draw = _("This match is a draw");

	const EsVersus* versus = match.versus->get();
	const size_t side = match.isHost() ? 0 : 1;   // the host is on the left
	if (!match.versus->isFlycast)
		return es_versus_watch(versus, port, side, view(started), view(won), view(lost), view(draw));
	const std::string folder = cache + "/versus";   // as rust/es-launch/src/flycast.rs
	return es_versus_watch_script(versus, view(folder), side, view(started), view(won), view(lost), view(draw));
}
