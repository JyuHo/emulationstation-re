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
		return found != games.cend() && (*found)->isFlycast ? *found : nullptr;
	}

	// Why this player cannot join, or nothing
	std::string refusal(const Versus& versus, FileData* game, const EsVersusPrints& theirs, EsVersusPrints& prints)
	{
		const VersusFiles files = VersusFiles::check(versus, game);
		if (!files.isRight())
			return versus.name + "\n" + files.advice();
		if (!VersusGames::readPrints(versus, game, prints))
			return VersusProgram::notInstalled(versus);
		if (prints.core != theirs.core)
			return _("You do not have the same version of Flycast as the other player. Update it on both computers.");
		return "";
	}

	std::shared_ptr<VersusMatch> toMatch(const std::shared_ptr<const Versus>& versus, const VersusCode& code, const std::shared_ptr<VersusTunnel>& tunnel)
	{
		auto match = std::make_shared<VersusMatch>();
		match->versus = versus;
		match->nickname = VersusGames::playerName();
		match->password = code.password;
		match->tunnel = tunnel;
		match->bridgePort = tunnel->port();
		return match;
	}
}   // namespace

std::shared_ptr<VersusMatch> VersusAgreement::host(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, std::chrono::seconds patience,
    const VersusProgress& progress, std::string& error)
{
	const VersusFiles files = VersusFiles::check(*versus, game);
	EsVersusPrints prints{};
	if (!files.isRight())
		error = versus->name + "\n" + files.advice();
	else if (!VersusGames::readPrints(*versus, game, prints))
		error = VersusProgram::notInstalled(*versus);
	const auto tunnel = error.empty() ? VersusTunnel::open(code, true) : nullptr;
	if (tunnel == nullptr)
	{
		if (error.empty())
			error = _("THE MATCH CANNOT START.");
		return nullptr;
	}
	tunnel->mail().offer(write(false, *versus, prints));
	if (listen(tunnel->mail(), true, patience, progress, error))
		return toMatch(versus, code, tunnel);
	if (error.empty() && !progress.isCancelled())
		error = _("Nobody came. Start the match again.");
	return nullptr;
}

std::shared_ptr<VersusMatch> VersusAgreement::join(const VersusCode& code, std::chrono::seconds patience, const VersusProgress& progress, FileData*& game, std::string& error)
{
	const auto tunnel = VersusTunnel::open(code, false);
	if (tunnel == nullptr)
		return nullptr;
	const auto message = listen(tunnel->mail(), false, patience, progress, error);
	EsVersusHello hello{};
	if (!message || !es_versus_read_hello(view(*message), &hello))
		return nullptr;

	const std::string id = Utils::RustText::text(hello.game);
	const auto versus = find(id);
	if (versus == nullptr)
	{
		error = _("This version of ES does not know the game of this match:") + " " + id;
		return nullptr;
	}
	game = VersusGames::findGame(*versus);
	EsVersusPrints prints{};
	error = refusal(*versus, game, hello.prints, prints);
	if (!error.empty())
		return nullptr;
	tunnel->mail().send(write(true, *versus, prints));
	auto match = toMatch(versus, code, tunnel);
	match->room.emplace().game = id;
	return match;
}
