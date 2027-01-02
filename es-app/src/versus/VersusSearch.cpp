#include "versus/VersusSearch.h"

#include "FileData.h"
#include "es_rust_online_play.h"
#include "utils/RustText.h"
#include "versus/OnlinePlayHost.h"
#include "versus/VersusMeetingReader.h"

#include <utility>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	EsVersusSearch* open(const Versus& versus, FileData* game)
	{
		const std::string path = game->getPath();
		return es_versus_open_search(OnlinePlayHost::get(), versus.get(), game, view(path));
	}

	void setOpponent(void* out, const EsVersusOpponent* opponent) noexcept
	{
		*static_cast<VersusOpponent*>(out) = { text(opponent->name), text(opponent->code), text(opponent->relay), text(opponent->avatar), opponent->ping, opponent->isHost };
	}
}   // namespace

VersusSearch::VersusSearch(std::shared_ptr<const Versus> versus, FileData* game)
    : mVersus(std::move(versus)), mSearch(open(*mVersus, game), es_versus_close_search)
{
}

std::shared_ptr<VersusMatch> VersusSearch::run(const VersusProgress& progress, std::string& error)
{
	VersusJoin found;
	const EsVersusProgress page = progress.forRust();
	es_versus_run_search(get(), &page, &found, VersusMeetingReader::read);
	return VersusMeetingReader::take(found, mVersus, error);
}

bool VersusSearch::accept(const VersusProgress& progress, std::string& error)
{
	error.clear();
	const EsVersusProgress page = progress.forRust();
	return es_versus_accept_opponent(get(), &page, &error, Utils::RustText::append);
}

std::shared_ptr<VersusMatch> VersusSearch::meet(FileData* game, const VersusProgress& progress, std::string& error)
{
	VersusJoin found;
	const std::string path = game->getPath();
	const EsVersusProgress page = progress.forRust();
	es_versus_meet_opponent(get(), game, view(path), &page, &found, VersusMeetingReader::read);
	return VersusMeetingReader::take(found, mVersus, error);
}

void VersusSearch::leave()
{
	es_versus_leave_search(get());
}

VersusOpponent VersusSearch::opponent() const
{
	VersusOpponent opponent;
	es_versus_opponent(get(), &opponent, setOpponent);
	return opponent;
}
