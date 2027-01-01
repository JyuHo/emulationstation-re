// Batch and entry points of the save synchronization: a whole library is split in chunks of
// MAX_ROMS, and the per-game calls prepare one job and run the same negotiation.
#include "romm/RommSavesInternal.h"

#include "LocaleES.h"
#include "es_rust.h"
#include "es_rust_romm_save_local.h"
#include "romm/RommSync.h"
#include "SaveStateRepository.h"
#include "FileData.h"
#include "Log.h"
#include "SystemData.h"
#include "Window.h"
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommSaveLayout.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Romm
{
	namespace SaveDetail
	{
		void refreshSaveStates()
		{
			Window* window = RommSync::getWindow();
			if (window == nullptr)
				return;

			window->postToUiThread([]
			    {
				for (SystemData* system : SystemData::sSystemVector)
					if (system != nullptr && system->getSaveStateRepository() != nullptr)
						system->getSaveStateRepository()->refresh(); });
		}

		bool completeSession(RommClient& client, long long sessionId, int completed, int failed)
		{
			if (sessionId <= 0)
				return true;

			std::string body;
			es_romm_save_session_complete(completed, failed, &body, Utils::RustText::append);

			HttpResult res = client.postJson("/api/sync/sessions/" + std::to_string(sessionId) + "/complete", body, &cancel);
			if (!res.ok())
				LOG(LogWarning) << "RomM: unable to complete save sync session " << sessionId << ": " << errorDetail(res);

			return res.ok();
		}
	}   // namespace SaveDetail

	using namespace SaveDetail;

	SaveCheck RommSaves::beforeLaunch(FileData* game, SaveConflict& conflict, std::string& message)
	{
		SaveJob job;
		if (!prepare(game, job))
			return SaveCheck::Ready;

		if (!syncJobs({ job }, ConflictPolicy::Skip, conflict, message))
		{
			if (message.empty())
				message = _("SAVE SYNC FAILED");
			return SaveCheck::Failed;
		}

		return conflict.empty() ? SaveCheck::Ready : SaveCheck::Conflict;
	}

	bool RommSaves::resolve(FileData* game, bool useServer, std::string& message)
	{
		SaveJob job;
		if (!prepare(game, job))
			return false;

		SaveConflict conflict;
		return syncJobs({ job }, useServer ? ConflictPolicy::UseServer : ConflictPolicy::KeepLocal, conflict, message);
	}

	// The server accepts a bounded number of roms per negotiation, so the library is sent in chunks;
	// the conflicts of all chunks are counted together for the menu.
	bool RommSaves::syncAll(std::string& message)
	{
		RommConfig config = RommConfig::load();
		if (!es_romm_save_sync_enabled(config.syncSaves, config.isUsable()))
			return false;

		std::vector<SaveJob> jobs;
		std::set<std::string> seen;

		for (SystemData* system : SystemData::sSystemVector)
		{
			if (system == nullptr || !system->isGameSystem() || system->isCollection() || system->getRootFolder() == nullptr)
				continue;

			for (FileData* game : system->getRootFolder()->getFilesRecursive(GAME))
			{
				SaveJob job;
				if (prepare(game, job) && seen.insert(job.path).second)
					jobs.push_back(job);
			}
		}

		if (jobs.empty())
		{
			setStatus(_("NO ROMM SAVES TO SYNC"));
			message = _("NO ROMM SAVES TO SYNC");
			return true;
		}

		SaveConflict allConflicts;
		bool ok = true;
		const size_t maxRoms = es_romm_save_max_roms();
		for (size_t first = 0; first < jobs.size(); first += maxRoms)
		{
			size_t last = es_romm_save_batch_end(jobs.size(), first);
			std::vector<SaveJob> chunk(jobs.cbegin() + first, jobs.cbegin() + last);

			SaveConflict conflict;
			std::string error;
			if (!syncJobs(chunk, ConflictPolicy::Skip, conflict, error))
			{
				ok = false;
				message = error;
				break;
			}

			if (es_romm_save_conflict_merge(&allConflicts.count, conflict.count) == 1)
				allConflicts = conflict;
		}

		if (allConflicts.empty())
			SaveDetail::pendingConflicts = 0;
		else
		{
			SaveDetail::pendingConflicts = allConflicts.count;
			std::string summary = std::to_string(allConflicts.count) + " " + _("SAVE CONFLICTS");
			setStatus(summary);
			message = summary;
		}

		return ok;
	}
}   // namespace Romm
