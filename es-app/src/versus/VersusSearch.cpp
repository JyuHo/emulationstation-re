#include "versus/VersusSearch.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/StringUtil.h"
#include "versus/VersusFlycast.h"
#include "versus/VersusGames.h"
#include "versus/VersusProgram.h"
#include "versus/VersusMeeting.h"
#include "versus/VersusRelays.h"

#include <utility>

VersusSearch::VersusSearch(std::shared_ptr<const Versus> versus, FileData* game)
    : mVersus(std::move(versus)), mGame(game)
{
}

std::shared_ptr<VersusMatch> VersusSearch::run(const VersusProgress& progress, std::string& error)
{
	while (find(progress, error))
	{
		progress.tell(_("PLAYER FOUND:") + " " + mOpponent.label());
		if (accept(progress, error))
			return progress.pause(2500) ? meet(mGame, progress, error) : nullptr;
		if (!error.empty())
			break;
	}
	return nullptr;
}

bool VersusSearch::find(const VersusProgress& progress, std::string& error)
{
	if (mRequest.empty())
	{
		progress.tell(_("CHECKING YOUR CONNECTION"));
		if (!measure(error))
			return false;
	}
	progress.tell(_("LOOKING FOR A PLAYER"));
	if (!progress.isCancelled() && wait(progress, error))
		return true;
	leave();
	return false;
}

// How far each relay is, and what to ask to the server
bool VersusSearch::measure(std::string& error)
{
	mRelays = VersusRelays::findAll(error);
	const auto relays = VersusRelays::measure(mRelays);
	if (relays.empty())
	{
		if (error.empty())
			error = _("Your connection does not reach any relay, or is too slow for a match.");
		return false;
	}
	mRequest = VersusGames::searchRequest(*mVersus, mGame, relays);
	if (mRequest.empty())
		error = VersusProgram::notInstalled(*mVersus);
	return !mRequest.empty();
}

bool VersusSearch::wait(const VersusProgress& progress, std::string& error)
{
	const VersusServer server(progress.isCancelled);
	mTicket = server.search(mRequest, error);
	while (mTicket && !progress.isCancelled())
	{
		const auto state = server.wait(*mTicket, mOpponent, error);
		if (state == EsVersusSearchState::Matched)
			return true;
		if (state == EsVersusSearchState::Wrong)
			return false;
		if (state == EsVersusSearchState::Unknown && progress.pause(2000))   // the server started again
			mTicket = server.search(mRequest, error);
	}
	return false;
}

bool VersusSearch::accept(const VersusProgress& progress, std::string& error)
{
	const VersusServer server(progress.isCancelled);
	auto state = EsVersusSearchState::Waiting;
	while (mTicket && state == EsVersusSearchState::Waiting && !progress.isCancelled())
		state = server.accept(*mTicket, error);
	if (state == EsVersusSearchState::Ready)
		return true;
	leave();
	return false;
}

void VersusSearch::leave()
{
	if (const auto ticket = std::exchange(mTicket, std::nullopt))
		VersusServer::leave(*ticket);
}

std::shared_ptr<VersusMatch> VersusSearch::meet(FileData* game, const VersusProgress& progress, std::string& error)
{
	const auto code = VersusCode::read(mOpponent.code);
	if (!code)
		return nullptr;
	std::shared_ptr<VersusMatch> match;
	if (mVersus->isFlycast)
		match = VersusFlycast::meet(mVersus, game, *code, mOpponent.isHost, progress, error);
	else if (mOpponent.isHost)
		match = VersusMeeting::host(mVersus, game, *code, mRelays[mOpponent.relay], error);
	else
	{
		progress.tell(Utils::String::format(_("%s STARTS THE MATCH").c_str(), mOpponent.name.c_str()));
		match = VersusMeeting::join(mVersus, *code, progress, error);
	}
	if (match != nullptr)
	{
		match->ticket = mTicket.value_or("");
		match->ping = mOpponent.ping;
	}
	return match;
}
