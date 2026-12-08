// Negotiation of a save synchronization: the local slots are described to the server, its operations
// are applied (upload, download, delete, or a conflict resolved by the policy), and the session is
// closed with the counts. The operations run sequentially, so a failure does not cancel the others.
#include "romm/RommSavesInternal.h"

#include "Log.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommSaveLayout.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <algorithm>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace Romm
{
	using namespace SaveDetail;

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
		std::set<int> romIds;
		std::set<std::string> emulators;

		for (size_t i = 0; i < jobs.size(); i++)
		{
			const SaveJob& job = jobs[i];
			byRom[job.romId] = &job;
			romIds.insert(job.romId);
			emulators.insert(job.layout.emulator);
			emulators.insert(emulatorOf(job));

			std::string error;
			if (!makeRefs(job, refs[i], error))
			{
				message = error;
				return false;
			}
		}

		std::string body = "{\"device_id\":";
		if (config.deviceId.empty())
			body += "null";
		else
			body += "\"" + Json::escape(config.deviceId) + "\"";

		body += ",\"saves\":[";
		bool firstSave = true;
		for (size_t i = 0; i < jobs.size(); i++)
		{
			for (auto& ref : refs[i])
			{
				if (!firstSave)
					body += ',';
				firstSave = false;

				body += "{\"rom_id\":" + std::to_string(jobs[i].romId) +
				    ",\"file_name\":\"" + Json::escape(ref.fileName) + "\"" +
				    ",\"slot\":\"" + Json::escape(ref.slot) + "\"" +
				    ",\"emulator\":\"" + Json::escape(ref.emulator) + "\"" +
				    ",\"content_hash\":\"" + Json::escape(ref.hash) + "\"" +
				    ",\"updated_at\":\"" + Json::escape(ref.updatedAt) + "\"" +
				    ",\"file_size_bytes\":" + std::to_string(ref.size) + "}";
			}
		}
		body += "],\"rom_ids\":[";

		bool firstRom = true;
		for (int id : romIds)
		{
			if (!firstRom)
				body += ',';
			firstRom = false;
			body += std::to_string(id);
		}
		body += "],\"emulators\":[";

		bool firstEmulator = true;
		for (auto& emulator : emulators)
		{
			if (!firstEmulator)
				body += ',';
			firstEmulator = false;
			body += "\"" + Json::escape(emulator) + "\"";
		}
		body += "],\"restore_unlisted\":true}";

		RommClient client(config);
		HttpResult res = client.postJson("/api/sync/negotiate", body, &cancel);
		if (!res.ok())
		{
			message = errorDetail(res);
			return false;
		}

		rapidjson::Document doc;
		doc.Parse(res.body.c_str());
		if (doc.HasParseError() || !doc.IsObject() || !doc.HasMember("operations") || !doc["operations"].IsArray())
		{
			message = _("INVALID SERVER RESPONSE");
			return false;
		}

		long long sessionId = Json::integer(doc, "session_id", 0);
		int completed = 0;
		int failed = 0;
		bool statesChanged = false;

		for (auto& op : doc["operations"].GetArray())
		{
			if (cancel)
				break;

			std::string action = Json::str(op, "action");
			int romId = (int)Json::integer(op, "rom_id", 0);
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

			if (action == "no_op")
				continue;

			if (slot.empty())
			{
				LOG(LogInfo) << "RomM: save " << saveId << " of " << job.path << " has no slot, left as an archive";
				continue;
			}

			if (action == "conflict")
			{
				if (policy == ConflictPolicy::Skip)
				{
					LOG(LogInfo) << "RomM: save conflict for " << job.path << " (" << slot << ")";
					if (conflict.empty())
					{
						conflict.gamePath = job.path;
						conflict.gameName = job.name;
						conflict.remoteDate = Json::str(op, "server_updated_at");
						const LocalRef* ref = findRef(refs[jobIndex], slot);
						if (ref != nullptr)
							conflict.localDate = ref->updatedAt;
					}
					conflict.count++;
					continue;
				}

				if (policy == ConflictPolicy::KeepLocal && findRef(refs[jobIndex], slot) == nullptr)
					action = "download";   // nothing local to keep
				else
					action = policy == ConflictPolicy::UseServer ? "download" : "upload";
			}

			std::string error;
			bool ok = false;

			if ((action == "download" || action == "delete") && !canPlace(job, slot))
			{
				LOG(LogInfo) << "RomM: no local save location for " << job.path << " (" << slot << "), skipped";
				continue;
			}

			if (action == "upload")
			{
				const LocalRef* ref = findRef(refs[jobIndex], slot);
				if (ref != nullptr)
					ok = uploadSave(client, job, *ref, sessionId);
				else
					error = _("NO LOCAL SAVE TO UPLOAD");
			}
			else if (action == "download")
			{
				ok = downloadSave(client, job, refs[jobIndex], slot, saveId, fileName, sessionId, error);
			}
			else if (action == "delete")
			{
				ok = deleteLocal(job, refs[jobIndex], slot, error);
			}

			if (ok)
			{
				completed++;
				if (action != "upload" && Utils::String::startsWith(slot, STATE_SLOT))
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

		if (!conflict.empty())
			SaveDetail::pendingConflicts = conflict.count;
		else if (policy != ConflictPolicy::Skip)
			SaveDetail::pendingConflicts = 0;

		std::string summary = _("SAVES UP TO DATE");
		if (completed > 0 || failed > 0)
		{
			summary = _("SAVES SYNCED") + ": " + std::to_string(completed);
			if (failed > 0)
				summary += " (" + std::to_string(failed) + " " + _("FAILED") + ")";
			if (!conflict.empty())
				summary += " - " + std::to_string(conflict.count) + " " + _("CONFLICTS");
		}
		else if (!conflict.empty())
			summary = std::to_string(conflict.count) + " " + _("SAVE CONFLICTS");

		setStatus(summary);
		LOG(LogInfo) << "RomM: " << summary;
		message = summary;
		return failed == 0 || completed > 0;
	}
}   // namespace Romm
