#include "versus/VersusAgreement.h"

#include "FileData.h"
#include "es_rust_online_play.h"
#include "utils/RustText.h"
#include "versus/OnlinePlayHost.h"
#include "versus/VersusMeetingReader.h"

using Utils::RustText::view;

std::shared_ptr<VersusMatch> VersusAgreement::host(const std::shared_ptr<const Versus>& versus, FileData* game, const VersusCode& code, std::chrono::seconds patience,
    const VersusProgress& progress, std::string& error)
{
	VersusJoin found;
	const std::string path = game->getPath();
	const EsVersusProgress page = progress.forRust();
	es_versus_host(OnlinePlayHost::get(), versus->get(), game, view(path), view(code.text), static_cast<uint32_t>(patience.count()), &page, &found, VersusMeetingReader::read);
	return VersusMeetingReader::take(found, versus, error);
}

VersusJoin VersusAgreement::join(const VersusCode& code, std::chrono::seconds patience, const VersusProgress& progress)
{
	VersusJoin found;
	const EsVersusProgress page = progress.forRust();
	es_versus_join(OnlinePlayHost::get(), view(code.text), static_cast<uint32_t>(patience.count()), &page, &found, VersusMeetingReader::read);
	return found;
}

void VersusAgreement::accept(const VersusMatch& match)
{
	if (match.tunnel != nullptr)
		es_versus_accept(match.tunnel.get());
}
