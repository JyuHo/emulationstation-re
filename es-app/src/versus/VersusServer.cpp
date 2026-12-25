#include "versus/VersusServer.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/VersusHttp.h"

#include <chrono>
#include <utility>

using namespace Utils;

namespace
{
	std::string ticketBody(const std::string& ticket)
	{
		return R"({"ticket":")" + ticket + R"("})";
	}

	void setOpponent(void* out, const EsVersusOpponent* opponent) noexcept
	{
		*static_cast<VersusOpponent*>(out) = { RustText::text(opponent->name), RustText::text(opponent->code),
			RustText::text(opponent->relay), RustText::text(opponent->avatar), opponent->ping, opponent->isHost };
	}
}   // namespace

VersusServer::VersusServer(std::function<bool()> isCancelled)
    : mIsCancelled(std::move(isCancelled))
{
}

std::optional<std::string> VersusServer::search(const std::string& request, std::string& error) const
{
	const std::string answer = VersusHttp::ask("/v1/search", request, mIsCancelled, error);
	std::string ticket;
	es_versus_ticket(RustText::view(answer), &ticket, RustText::append);
	if (!ticket.empty())
		return ticket;
	if (error.empty())
		error = _("The server does not answer");
	return std::nullopt;
}

EsVersusSearchState VersusServer::wait(const std::string& ticket, VersusOpponent& opponent, std::string& error) const
{
	const std::string answer = VersusHttp::ask("/v1/wait", ticketBody(ticket), mIsCancelled, error);
	return es_versus_search_state(RustText::view(answer), &opponent, setOpponent);
}

EsVersusSearchState VersusServer::accept(const std::string& ticket, std::string& error) const
{
	VersusOpponent known;
	const std::string answer = VersusHttp::ask("/v1/accept", ticketBody(ticket), mIsCancelled, error);
	return es_versus_search_state(RustText::view(answer), &known, setOpponent);
}

std::unique_ptr<HttpReq> VersusServer::askPlayers()
{
	return VersusHttp::get("/v1/players");
}

void VersusServer::leave(const std::string& ticket)
{
	std::string error;
	const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(3);
	VersusHttp::ask("/v1/leave", ticketBody(ticket), [end]
	    { return std::chrono::steady_clock::now() > end; }, error);
}

void VersusServer::forget(const std::string& key, std::string& error)
{
	std::string request;
	es_online_forget(RustText::view(key), &request, RustText::append);
	VersusHttp::ask("/v1/forget", request, []
	    { return false; }, error);
}

void VersusServer::replace(const std::string& key, const std::string& next, std::string& error)
{
	std::string request;
	es_online_replace(RustText::view(key), RustText::view(next), &request, RustText::append);
	VersusHttp::ask("/v1/replace", request, []
	    { return false; }, error);
}
