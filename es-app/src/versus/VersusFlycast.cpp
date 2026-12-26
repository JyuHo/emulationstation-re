#include "versus/VersusFlycast.h"

#include "LocaleES.h"
#include "guis/GuiVersusSearch.h"
#include "versus/VersusAgreement.h"

#include <chrono>

std::shared_ptr<VersusMatch> VersusFlycast::meet(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, bool isHost,
    const VersusProgress& progress, std::string& error)
{
	constexpr auto patience = std::chrono::seconds(60);

	progress.tell(_("CONNECTING THE PLAYERS"));
	auto match = isHost ? VersusAgreement::host(versus, game, code, patience, progress, error) : VersusAgreement::join(code, patience, progress, game, error);
	if (match == nullptr && error.empty() && !progress.isCancelled())
		error = _("The other player did not start the match. Search again.");
	return match;
}

void VersusFlycast::waitForFriend(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const std::string& code)
{
	constexpr auto patience = std::chrono::minutes(11);   // the server does not wait longer

	GuiVersusSearch::open(window, versus, game, [versus, game, code, patience](const VersusProgress& progress, VersusSearchResult& result)
	    {
		    progress.tell(_("WAITING FOR YOUR FRIEND"));
		    if (const auto read = VersusCode::read(code))
			    result.match = VersusAgreement::host(versus, game, *read, patience, progress, result.error); });
}

std::shared_ptr<VersusMatch> VersusFlycast::joinFriend(const VersusCode& code, FileData*& game, std::string& error)
{
	constexpr auto patience = std::chrono::seconds(5);

	const VersusProgress progress = { []
		{ return false; }, [](const std::string&) {} };
	std::string reason;
	auto match = VersusAgreement::join(code, patience, progress, game, reason);
	if (match != nullptr || !reason.empty())
		error = reason;
	return match;
}
