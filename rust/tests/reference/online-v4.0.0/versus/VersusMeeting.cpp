#include "versus/VersusMeeting.h"

#include "LocaleES.h"
#include "guis/GuiVersusSearch.h"
#include "versus/VersusAgreement.h"

#include <chrono>

namespace
{
	std::shared_ptr<VersusMatch> join(const VersusCode& code, std::chrono::seconds patience, const VersusProgress& progress, std::string& error)
	{
		const VersusJoin found = VersusAgreement::join(code, patience, progress);
		error = found.error;
		if (found.match != nullptr)
			VersusAgreement::accept(*found.match);
		return found.match;
	}
}   // namespace

std::shared_ptr<VersusMatch> VersusMeeting::meet(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, bool isHost,
    const VersusProgress& progress, std::string& error)
{
	constexpr auto patience = std::chrono::seconds(60);

	progress.tell(_("CONNECTING THE PLAYERS"));
	auto match = isHost ? VersusAgreement::host(versus, game, code, patience, progress, error) : join(code, patience, progress, error);
	if (match == nullptr && error.empty() && !progress.isCancelled())
		error = _("The other player did not start the match. Search again.");
	return match;
}

void VersusMeeting::waitForFriend(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const std::string& code)
{
	constexpr auto patience = std::chrono::minutes(11);   // the server does not wait longer

	GuiVersusSearch::open(window, versus, game, [versus, game, code, patience](const VersusProgress& progress, VersusSearchResult& result)
	    {
		    progress.tell(_("WAITING FOR YOUR FRIEND"));
		    if (const auto read = VersusCode::read(code))
			    result.match = VersusAgreement::host(versus, game, *read, patience, progress, result.error); });
}
