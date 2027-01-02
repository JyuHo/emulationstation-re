#include "romm/RommBios.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust_romm_game_files.h"
#include "romm/RommHost.h"
#include "utils/RustText.h"

using Utils::RustText::view;

static void follow(void* progress, EsText file) noexcept
{
	if (const auto& tell = *static_cast<const Romm::BiosProgress*>(progress))
		tell(Utils::RustText::text(file));
}

static Romm::BiosDownloadResult result(const EsRommBiosOutcome& outcome)
{
	return { outcome.downloaded, outcome.unavailable, outcome.failed };
}

bool Romm::hasBiosReport()
{
	return ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::BIOSINFORMATION);
}

Romm::BiosDownloadResult Romm::downloadMissingBios(const std::string& system, bool hasReport, const BiosProgress& progress)
{
	return result(es_romm_bios_download_missing(host(), view(system), hasReport, const_cast<BiosProgress*>(&progress), follow));
}

Romm::BiosDownloadResult Romm::downloadAllFirmware(const BiosProgress& progress)
{
	return result(es_romm_bios_download_all(host(), const_cast<BiosProgress*>(&progress), follow));
}

size_t Romm::firmwareCount()
{
	return es_romm_bios_count(host());
}

// The launch is re-entered once the check is done: remember the game so the second pass skips it
void Romm::markBiosChecked(FileData* game)
{
	const std::string path = game != nullptr ? game->getSourceFileData()->getPath() : "";
	es_romm_bios_checked(view(path));
}

bool Romm::shouldCheckBiosAtLaunch(FileData* game)
{
	if (game == nullptr || game->getType() != GAME)
		return false;

	FileData* source = game->getSourceFileData();
	const std::string path = source->getPath();
	const std::string system = source->getSystem()->getName();
	return es_romm_bios_must_check(host(), view(path), view(system), Settings::getInstance()->getBool("CheckBiosesAtLaunch"), hasBiosReport());
}
