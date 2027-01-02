#include "versus/VersusMeeting.h"

#include "LocaleES.h"
#include "guis/GuiVersusSearch.h"
#include "versus/VersusAgreement.h"

#include <chrono>

void VersusMeeting::waitForFriend(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const std::string& code)
{
	constexpr auto patience = std::chrono::minutes(11);   // the server does not wait longer

	GuiVersusSearch::open(window, versus, game, [versus, game, code, patience](const VersusProgress& progress, VersusSearchResult& result)
	    {
		    progress.tell(_("WAITING FOR YOUR FRIEND"));
		    if (const auto read = VersusCode::read(code))
			    result.match = VersusAgreement::host(versus, game, *read, patience, progress, result.error); });
}
