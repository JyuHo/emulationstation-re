// Negotiation of a save synchronization: the local slots are described to the server, its operations
// are applied (upload, download, delete, or a conflict resolved by the policy), and the session is
// closed with the counts. The operations run sequentially, so a failure does not cancel the others.
#include "es_rust.h"
#include "romm/RommSavesInternal.h"

#include "Log.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommJson.h"
#include "romm/RommSaveLayout.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace Romm
{
	using namespace SaveDetail;

	// The request that describes the local slots. The games and emulators without a save are there too
	static std::string negotiationRequest(const std::string& deviceId, const std::vector<SaveJob>& jobs, const std::vector<std::vector<LocalRef>>& refs, const std::vector<int32_t>& romIds, const std::vector<std::string>& emulators)
	{
		using Utils::RustText::view;

		std::vector<EsRommLocalSave> saves;
		for (size_t i = 0; i < jobs.size(); i++)
			for (const auto& ref : refs[i])
				saves.push_back({ jobs[i].romId, view(ref.fileName), view(ref.slot), view(ref.emulator), view(ref.hash), view(ref.updatedAt), ref.size });

		const std::vector<EsText> names = Utils::RustText::views(emulators);
		std::string body;
		es_romm_sync_request(view(deviceId), { saves.data(), saves.size() }, { romIds.data(), romIds.size() }, { names.data(), names.size() }, &body, Utils::RustText::append);
		return body;
	}

	// The negotiation sends one description per local slot and receives the operations to apply. A
	// conflict follows the policy: skip records the first conflict for the dialog, keep-local uploads
	// unless nothing local exists, and use-server downloads. A missing local location skips the slot
	// instead of failing the run, and the session is closed even when some operations failed.
	bool RommSaves::syncJobs(const std::vector<SaveJob>& jobs, ConflictPolicy policy, SaveConflict& conflict, std::string& message)
	{
		RommConfig config = RommConfig::load();
		if (!config.syncSaves || !config.isUsable())
			return false;

		std::unique_lock<std::mutex> syncLock(syncMutex);

		std::map<int, const SaveJob*> byRom;
		std::vector<std::vector<LocalRef>> refs(jobs.size());
		std::vector<int32_t> romIds;
		std::vector<std::string> emulators;

		for (size_t i = 0; i < jobs.size(); i++)
		{
			const SaveJob& job = jobs[i];
			byRom[job.romId] = &job;
			romIds.push_back(job.romId);
			emulators.push_back(job.layout.emulator);
			emulators.push_back(emulatorOf(job));

			std::string error;
			if (!makeRefs(job, refs[i], error))
			{
				message = error;
				return false;
			}
		}

		const std::string body = negotiationRequest(config.deviceId, jobs, refs, romIds, emulators);

		RommClient client(config);
		HttpResult res = client.postJson("/api/sync/negotiate", body, &cancel);
		if (!res.ok())
		{
			message = errorDetail(res);
			return false;
		}

		Utils::Json::Document doc;
		if (!doc.parse(res.body) || !doc.root()["operations"].isArray())
		{
			message = _("INVALID SERVER RESPONSE");
			return false;
		}

		long long sessionId = Json::integer(doc.root(), "session_id", 0);
		int completed = 0;
		int failed = 0;
		bool statesChanged = false;

		for (const Utils::Json::Value& op : doc.root()["operations"].children())
		{
			if (cancel)
				break;

			std::string action = Json::str(op, "action");
			int romId = Json::smallInteger(op, "rom_id", 0);
			long long saveId = Json::integer(op, "save_id", 0);
			std::string slot = Json::str(op, "slot");
			std::string fileName = Json::str(op, "file_name");

			auto jobIt = byRom.find(romId);
			if (jobIt == byRom.cend())
				continue;

			const SaveJob& job = *jobIt->second;
			size_t jobIndex = (size_t)(std::find_if(jobs.cbegin(), jobs.cend(), [romId](const SaveJob& j)
			                               { return j.romId == romId; }) -
			    jobs.cbegin());

			const LocalRef* ref = findRef(refs[jobIndex], slot);
			const EsRommStep step = es_romm_sync_step(Utils::RustText::view(action), Utils::RustText::view(slot), static_cast<uint8_t>(policy), ref != nullptr,
			    es_romm_save_can_place(Utils::RustText::view(slot), job.layout.hasSave(), job.layout.hasStates()));

			std::string error;
			bool ok = false;
			const auto addConflict = [&]
			{
				LOG(LogInfo) << "RomM: save conflict for " << job.path << " (" << slot << ")";
				if (conflict.empty())
				{
					conflict.gamePath = job.path;
					conflict.gameName = job.name;
					conflict.remoteDate = Json::str(op, "server_updated_at");
					if (ref != nullptr)
						conflict.localDate = ref->updatedAt;
				}
				conflict.count++;
			};

			switch (step)
			{
			case ES_ROMM_NOTHING:
				continue;

			case ES_ROMM_ARCHIVE:
				LOG(LogInfo) << "RomM: save " << saveId << " of " << job.path << " has no slot, left as an archive";
				continue;

			case ES_ROMM_CONFLICT:
				addConflict();
				continue;

			case ES_ROMM_NO_PLACE:
				LOG(LogInfo) << "RomM: no local save location for " << job.path << " (" << slot << "), skipped";
				continue;

			case ES_ROMM_UPLOAD:
			{
				const UploadResult sent = ref == nullptr ? UploadResult::Failed : uploadSave(client, job, *ref, sessionId, policy == ConflictPolicy::KeepLocal);
				ok = sent == UploadResult::Done;

				// The local save is newer, but it does not come from the one of the server: the player chooses
				const uint8_t follow = es_romm_save_upload_followup(static_cast<uint8_t>(policy), static_cast<uint8_t>(sent), saveId);
				if (follow == 1)
				{
					addConflict();
					continue;
				}
				if (follow == 2)
					ok = downloadSave(client, job, refs[jobIndex], slot, saveId, fileName, sessionId, error);
				break;
			}

			case ES_ROMM_NOTHING_TO_UPLOAD:
				error = _("NO LOCAL SAVE TO UPLOAD");
				break;

			case ES_ROMM_DOWNLOAD:
				ok = downloadSave(client, job, refs[jobIndex], slot, saveId, fileName, sessionId, error);
				break;

			case ES_ROMM_DELETE:
				ok = deleteLocal(job, refs[jobIndex], slot, error);
				break;

			case ES_ROMM_UNKNOWN:
				break;
			}

			if (ok)
			{
				completed++;
				if (es_romm_save_states_changed(static_cast<uint8_t>(step), Utils::RustText::view(slot)))
					statesChanged = true;
			}
			else
			{
				failed++;
				LOG(LogWarning) << "RomM: save operation " << action << " failed for " << job.path << ": " << error;
			}
		}

		completeSession(client, sessionId, completed, failed);
		if (statesChanged)
			refreshSaveStates();

		SaveDetail::pendingConflicts = es_romm_save_pending_conflicts_after(static_cast<uint8_t>(policy), SaveDetail::pendingConflicts.load(), conflict.count);

		const uint8_t summaryKind = es_romm_save_summary_kind(completed, failed, conflict.count);
		std::string summary = _("SAVES UP TO DATE");
		if (summaryKind == 1)
		{
			summary = _("SAVES SYNCED") + ": " + std::to_string(completed);
			if (failed > 0)
				summary += " (" + std::to_string(failed) + " " + _("FAILED") + ")";
			if (!conflict.empty())
				summary += " - " + std::to_string(conflict.count) + " " + _("CONFLICTS");
		}
		else if (summaryKind == 2)
			summary = std::to_string(conflict.count) + " " + _("SAVE CONFLICTS");

		setStatus(summary);
		LOG(LogInfo) << "RomM: " << summary;
		message = summary;
		return es_romm_save_sync_ok(completed, failed);
	}
}   // namespace Romm
