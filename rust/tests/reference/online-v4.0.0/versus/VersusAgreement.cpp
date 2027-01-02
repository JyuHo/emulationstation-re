#include "versus/VersusAgreement.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"
#include "versus/VersusProgram.h"
#include "versus/VersusTunnel.h"

#include <algorithm>
#include <functional>
#include <optional>

using Utils::RustText::view;

namespace
{
	std::string write(bool isReady, const Versus& versus, const EsVersusPrints& prints)
	{
		std::string message;
		const EsVersusHello hello = { isReady, prints, view(versus.id) };
		es_versus_write_hello(&hello, &message, Utils::RustText::append);
		return message;
	}

	// What the other player says. Nothing with an error, or when nobody speaks.
	std::optional<std::string> listen(VersusMailbox& mail, bool isReady, std::chrono::seconds patience, const VersusProgress& progress, std::string& error)
	{
		const auto end = std::chrono::steady_clock::now() + patience;
		while (mail.isOpen(error) && std::chrono::steady_clock::now() < end && progress.pause(50))
		{
			EsVersusHello hello{};
			const auto message = mail.takeHello();
			if (message && es_versus_read_hello(view(*message), &hello) && hello.isReady == isReady)
				return message;
		}
		if (progress.isCancelled())
			error.clear();
		return std::nullopt;
	}

	std::shared_ptr<const Versus> find(const std::string& id)
	{
		const auto games = VersusGames::load();
		const auto found = std::ranges::find_if(games, [&id](const auto& versus)
		    { return versus->id == id; });
		return found != games.cend() ? *found : nullptr;
	}

	// Null when this computer has no port for the game
	std::shared_ptr<VersusMatch> toMatch(const std::shared_ptr<const Versus>& versus, const VersusCode& code, const std::shared_ptr<VersusTunnel>& tunnel)
	{
		auto match = std::make_shared<VersusMatch>();
		match->versus = versus;
		match->nickname = VersusGames::playerName();
		match->password = code.password;
		match->bridgePort = tunnel->openGame(versus->isFlycast);
		match->tunnel = tunnel;
		return match->bridgePort != 0 ? match : nullptr;
	}

	// The game of the host is reached on this computer
	bool goToHost(VersusMatch& match)
	{
		VersusRoom& room = match.room.emplace();
		room.game = match.versus->id;
		room.address = "127.0.0.1";
		room.port = match.bridgePort;
		// RetroArch does not know how to give the password: the bridge does it
		return match.versus->isFlycast || match.openBridge();
	}

	// Why the host cannot play, or nothing
	std::string refusal(const Versus& versus, FileData* game, EsVersusPrints& prints)
	{
		const VersusFiles files = VersusFiles::check(versus, game);
		// a friend may have the same other version of a game of RetroArch: ES asks them
		if (!files.isRight() && (versus.isFlycast || !files.isDifferent()))
			return versus.name + "\n" + files.advice();
		return VersusGames::readPrints(versus, game, prints) ? "" : VersusProgram::notInstalled(versus);
	}
}   // namespace

std::shared_ptr<VersusMatch> VersusAgreement::host(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, std::chrono::seconds patience,
    const VersusProgress& progress, std::string& error)
{
	EsVersusPrints prints{};
	error = refusal(*versus, game, prints);
	const auto tunnel = error.empty() ? VersusTunnel::open(code, true) : nullptr;
	// before the other player comes: both games start together
	auto match = tunnel != nullptr ? toMatch(versus, code, tunnel) : nullptr;
	if (match == nullptr)
	{
		if (error.empty())
			error = _("THE MATCH CANNOT START.");
		return nullptr;
	}
	tunnel->mail().offer(write(false, *versus, prints));
	if (listen(tunnel->mail(), true, patience, progress, error))
		return match;
	if (error.empty() && !progress.isCancelled())
		error = _("Nobody came. Start the match again.");
	return nullptr;
}

VersusJoin VersusAgreement::join(const VersusCode& code, std::chrono::seconds patience, const VersusProgress& progress)
{
	VersusJoin found;
	const auto tunnel = VersusTunnel::open(code, false);
	const auto message = tunnel != nullptr ? listen(tunnel->mail(), false, patience, progress, found.error) : std::nullopt;
	EsVersusHello hello{};
	if (!message || !es_versus_read_hello(view(*message), &hello))
		return found;

	// the host says what the game is
	const std::string id = Utils::RustText::text(hello.game);
	const auto versus = find(id);
	if (versus == nullptr)
	{
		found.error = _("This version of ES does not know the game of this match:") + " " + id;
		return found;
	}
	found = VersusJoin::check(*versus, VersusGames::findGame(*versus), hello.prints);
	EsVersusPrints prints{};
	if (!found.error.empty() || !VersusGames::readPrints(*versus, found.game, prints))
		return found;
	auto match = toMatch(versus, code, tunnel);
	if (match == nullptr || !goToHost(*match))
	{
		found.error = _("THE MATCH CANNOT START.");
		return found;
	}
	match->ready = write(true, *versus, prints);
	found.match = std::move(match);
	return found;
}

void VersusAgreement::accept(const VersusMatch& match)
{
	if (match.tunnel != nullptr && !match.ready.empty())
		match.tunnel->mail().send(match.ready);
}
