#include "versus/VersusAgreement.h"

#include "es_rust.h"
#include "es_rust_versus_app.h"
#include "utils/RustText.h"
#include "versus/VersusAppText.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"
#include "versus/VersusJoinHost.h"
#include "versus/VersusTunnel.h"

#include <optional>
#include <utility>
#include <vector>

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
		if (games.empty())
			return nullptr;
		std::vector<const EsVersus*> items;
		items.reserve(games.size());
		for (const auto& versus : games)
			items.push_back(versus->get());
		const int64_t found = es_versus_find_by_id(view(id), items.data(), items.size());
		return found >= 0 ? games[static_cast<size_t>(found)] : nullptr;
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
		room.address = Utils::RustText::text(es_versus_host_room_address());
		room.port = match.bridgePort;
		// RetroArch does not know how to give the password: the bridge does it
		return match.versus->isFlycast || match.openBridge();
	}

	// Why the host cannot play, or nothing
	std::string refusal(const Versus& versus, FileData* game, EsVersusPrints& prints)
	{
		const VersusFiles files = VersusFiles::check(versus, game);
		VersusJoinHostContext hostContext{ versus, game, &files };
		const EsVersusJoinHost host = versusJoinHost(hostContext);
		std::string error;
		es_versus_refusal(versus.isFlycast, view(versus.name), view(versus.core), files.isRight(), files.isDifferent(), &host, &prints, &error,
		    appendVersusAppText);
		return error;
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
		es_versus_host_cannot_start(error.empty(), &error, appendVersusAppText);
		return nullptr;
	}
	tunnel->mail().offer(write(false, *versus, prints));
	if (listen(tunnel->mail(), true, patience, progress, error))
		return match;
	es_versus_host_timeout(error.empty(), progress.isCancelled(), &error, appendVersusAppText);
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
		es_versus_unknown_game(view(id), &found.error, appendVersusAppText);
		return found;
	}
	found = VersusJoin::check(*versus, VersusGames::findGame(*versus), hello.prints);
	EsVersusPrints prints{};
	if (!found.error.empty() || !VersusGames::readPrints(*versus, found.game, prints))
		return found;
	auto match = toMatch(versus, code, tunnel);
	if (match == nullptr || !goToHost(*match))
	{
		std::string error;
		es_versus_cannot_start(&error, appendVersusAppText);
		found.error = std::move(error);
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
