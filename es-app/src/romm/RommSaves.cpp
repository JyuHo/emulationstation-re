#include "romm/RommSaves.h"

#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommSaveLayout.h"
#include "romm/RommSync.h"

#include "FileData.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "SystemData.h"
#include "SaveStateRepository.h"
#include "Window.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "utils/md5.h"

#include <rapidjson/document.h>

#include <algorithm>
#include <cstring>
#include <ctime>
#include <map>
#include <mutex>
#include <set>

namespace Romm
{
	namespace
	{
		const char* const BATTERY_SLOT = "battery";
		const char* const STATE_SLOT = "state-";
		const size_t MAX_ROMS = 500;

		struct LocalRef
		{
			bool battery = false;
			std::string slot;
			std::string fileName;
			std::string emulator;
			std::string hash;
			std::string updatedAt;
			long long size = 0;
			std::string path;         // state file
			std::string screenshot;   // state screenshot
		};

		std::atomic<bool> sCancel(false);
		std::atomic<bool> sRunning(false);
		std::atomic<size_t> sPendingConflicts(0);
		std::mutex sStatusMutex;
		std::string sStatus;
		std::mutex sThreadMutex;
		std::mutex sSyncMutex;
		std::thread sThread;
		std::mutex sCheckedMutex;
		std::set<std::string> sChecked;

		std::string isoUtc(time_t t)
		{
			struct tm tmv;
#ifdef _WIN32
			gmtime_s(&tmv, &t);
#else
			gmtime_r(&t, &tmv);
#endif
			char buf[32];
			strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tmv);
			return buf;
		}

		time_t fileTime(const std::string& path)
		{
			return Utils::FileSystem::getFileModificationDate(path).getTime();
		}

		std::string fileIso(const std::string& path)
		{
			return isoUtc(fileTime(path));
		}

		std::string md5Bytes(const std::string& bytes)
		{
			return Utils::String::toLower(MD5(bytes).hexdigest());
		}

		void setStatus(const std::string& status)
		{
			std::unique_lock<std::mutex> lock(sStatusMutex);
			sStatus = status;
		}

		std::string emulatorOf(const SaveJob& job)
		{
			return job.layout.bankCore.empty() ? job.layout.emulator : job.layout.bankCore;
		}

		bool makeRefs(const SaveJob& job, std::vector<LocalRef>& refs, std::string& error)
		{
			const SaveLayout& layout = job.layout;

			if (layout.hasSave() && job.unit.hasSave())
			{
				std::string bytes;
				if (!RommSaveLayout::packSave(layout, job.unit, bytes))
				{
					error = _("UNABLE TO READ THE SAVE") + " " + job.path;
					return false;
				}

				LocalRef ref;
				ref.battery = true;
				ref.slot = BATTERY_SLOT;
				ref.emulator = job.layout.emulator;
				ref.hash = md5Bytes(bytes);
				ref.size = (long long)bytes.size();
				ref.fileName = job.unit.saveFiles.size() == 1 && !layout.saveIsFolder
				    ? Utils::FileSystem::getFileName(job.unit.saveFiles[0])
				    : layout.saveStem + ".zip";

				time_t newest = 0;
				for (auto& file : job.unit.saveFiles)
					newest = std::max(newest, fileTime(file));
				ref.updatedAt = isoUtc(newest);
				refs.push_back(ref);
			}

			for (auto& state : job.unit.states)
			{
				LocalRef ref;
				ref.slot = std::string(STATE_SLOT) + state.first;
				ref.fileName = Utils::FileSystem::getFileName(state.second.path);
				ref.emulator = emulatorOf(job);
				ref.hash = state.second.hash;
				ref.size = (long long)Utils::FileSystem::getFileSize(state.second.path);
				ref.updatedAt = fileIso(state.second.path);
				ref.path = state.second.path;
				ref.screenshot = state.second.screenshot;
				refs.push_back(ref);
			}

			return true;
		}

		const LocalRef* findRef(const std::vector<LocalRef>& refs, const std::string& slot)
		{
			for (auto& ref : refs)
				if (ref.slot == slot)
					return &ref;

			return nullptr;
		}

		bool canPlace(const SaveJob& job, const std::string& slot)
		{
			if (slot == BATTERY_SLOT)
				return job.layout.hasSave();

			return Utils::String::startsWith(slot, STATE_SLOT) && job.layout.hasStates();
		}

		std::string stateTarget(const SaveJob& job, const std::string& slot)
		{
			if (slot.size() <= strlen(STATE_SLOT))
				return "";

			return RommSaveLayout::stateFile(job.layout, slot.substr(strlen(STATE_SLOT)));
		}

		bool backupLocal(const SaveJob& job, const LocalRef& ref, std::string& error)
		{
			if (ref.path.empty() ? !job.unit.hasSave() : !Utils::FileSystem::exists(ref.path, false))
				return true;

			std::string dir = getConfigDirectory() + "/save-backups/" + job.system + "/" +
			    Utils::Time::timeToString(Utils::Time::now(), "%Y%m%d-%H%M%S");
			Utils::FileSystem::createDirectory(dir);

			std::vector<std::string> files;
			if (ref.battery)
				files = job.unit.saveFiles;
			else
			{
				files.push_back(ref.path);
				if (!ref.screenshot.empty())
					files.push_back(ref.screenshot);
			}

			for (auto& file : files)
			{
				if (!Utils::FileSystem::exists(file, false))
					continue;

				if (!Utils::FileSystem::copyFile(file, Utils::FileSystem::combine(dir, Utils::FileSystem::getFileName(file))))
				{
					error = _("UNABLE TO BACK UP THE SAVE") + " " + file;
					return false;
				}
			}

			return true;
		}

		bool uploadSave(RommClient& client, const SaveJob& job, const LocalRef& ref, long long sessionId)
		{
			std::string bytes;
			if (ref.battery)
			{
				if (!RommSaveLayout::packSave(job.layout, job.unit, bytes))
					return false;
			}
			else
			{
				if (!Utils::FileSystem::exists(ref.path, false))
					return false;

				bytes = Romm::readBinaryFile(ref.path);
			}

			std::string path = "/api/saves?rom_id=" + std::to_string(job.romId) +
			    "&emulator=" + HttpReq::urlEncode(ref.emulator) +
			    "&slot=" + HttpReq::urlEncode(ref.slot) +
			    "&content_hash=" + HttpReq::urlEncode(ref.hash);

			RommConfig config = RommConfig::load();
			if (!config.deviceId.empty())
				path += "&device_id=" + HttpReq::urlEncode(config.deviceId);
			if (sessionId > 0)
				path += "&session_id=" + std::to_string(sessionId);

			MultipartBody body;
			body.addFile("saveFile", ref.fileName, bytes);
			if (!ref.screenshot.empty() && Utils::FileSystem::exists(ref.screenshot, false))
				body.addFile("screenshotFile", Utils::FileSystem::getFileName(ref.screenshot), Romm::readBinaryFile(ref.screenshot));

			HttpResult res = client.postMultipart(path, body.finish(), body.boundary(), &sCancel);
			if (!res.ok())
			{
				LOG(LogWarning) << "RomM: save upload failed for " << job.path << " (" << ref.slot << "): " << errorDetail(res);
				return false;
			}

			LOG(LogInfo) << "RomM: save uploaded for " << job.path << " (" << ref.slot << ")";
			return true;
		}

		bool downloadSave(RommClient& client, const SaveJob& job, const std::vector<LocalRef>& refs,
		    const std::string& slot, long long saveId, const std::string& fileName, long long sessionId, std::string& error)
		{
			const LocalRef* ref = findRef(refs, slot);
			const bool battery = slot == BATTERY_SLOT;

			if (!battery)
			{
				std::string target = stateTarget(job, slot);
				if (target.empty())
				{
					error = _("UNKNOWN SAVE SLOT") + " " + slot;
					return false;
				}

				if (ref != nullptr && !backupLocal(job, *ref, error))
					return false;

				Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(target));
				std::string part = target + ".romm-part";

				RommConfig config = RommConfig::load();
				std::string path = "/api/saves/" + std::to_string(saveId) + "/content";
				if (!config.deviceId.empty())
					path += "?device_id=" + HttpReq::urlEncode(config.deviceId);
				if (sessionId > 0)
					path += (path.find('?') == std::string::npos ? "?" : "&") + std::string("session_id=") + std::to_string(sessionId);

				HttpResult res = client.download(path, part, nullptr, &sCancel);
				if (!res.ok())
				{
					Utils::FileSystem::removeFile(part);
					error = errorDetail(res);
					return false;
				}

				if (!Utils::FileSystem::renameFile(part, target, true))
				{
					Utils::FileSystem::removeFile(part);
					error = _("UNABLE TO WRITE THE SAVE STATE");
					return false;
				}

				LOG(LogInfo) << "RomM: save state downloaded for " << job.path << " (" << slot << ")";
				return true;
			}

			if (!job.layout.hasSave())
			{
				error = _("NO SAVE LOCATION FOR THIS GAME");
				return false;
			}

			if (ref != nullptr && !backupLocal(job, *ref, error))
				return false;

			Utils::FileSystem::createDirectory(job.layout.saveDir);
			std::string part = job.layout.saveDir + "/." + job.layout.saveStem + ".romm-part";

			RommConfig config = RommConfig::load();
			std::string path = "/api/saves/" + std::to_string(saveId) + "/content";
			if (!config.deviceId.empty())
				path += "?device_id=" + HttpReq::urlEncode(config.deviceId);
			if (sessionId > 0)
				path += (path.find('?') == std::string::npos ? "?" : "&") + std::string("session_id=") + std::to_string(sessionId);

			HttpResult res = client.download(path, part, nullptr, &sCancel);
			if (!res.ok())
			{
				Utils::FileSystem::removeFile(part);
				error = errorDetail(res);
				return false;
			}

			std::string shape = "SINGLE";
			if (Utils::String::endsWith(Utils::String::toLower(fileName), ".zip"))
				shape = job.layout.saveIsFolder ? "FOLDER" : "MULTI";

			if (!RommSaveLayout::placeSave(job.layout, part, shape, fileName))
			{
				Utils::FileSystem::removeFile(part);
				error = _("UNABLE TO WRITE THE SAVE");
				return false;
			}

			LOG(LogInfo) << "RomM: save downloaded for " << job.path << " (" << slot << ")";
			return true;
		}

		bool deleteLocal(const SaveJob& job, const std::vector<LocalRef>& refs, const std::string& slot, std::string& error)
		{
			const LocalRef* ref = findRef(refs, slot);
			if (ref == nullptr)
				return true;   // nothing of this slot on the device

			if (!backupLocal(job, *ref, error))
				return false;

			if (ref->battery)
				for (auto& file : job.unit.saveFiles)
					Utils::FileSystem::removeFile(file);
			else
			{
				Utils::FileSystem::removeFile(ref->path);
				if (!ref->screenshot.empty())
					Utils::FileSystem::removeFile(ref->screenshot);
			}

			return true;
		}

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

			std::string body = "{\"operations_completed\":" + std::to_string(completed) +
			    ",\"operations_failed\":" + std::to_string(failed) + "}";

			HttpResult res = client.postJson("/api/sync/sessions/" + std::to_string(sessionId) + "/complete", body, &sCancel);
			if (!res.ok())
				LOG(LogWarning) << "RomM: unable to complete save sync session " << sessionId << ": " << errorDetail(res);

			return res.ok();
		}
	}   // namespace

	bool RommSaves::prepare(FileData* game, SaveJob& job)
	{
		if (game == nullptr || game->getType() != GAME)
			return false;

		FileData* source = game->getSourceFileData();
		if (source == nullptr || source->isRemote())
			return false;

		int romId = RommCatalog::getRomId(source->getPath());
		if (romId <= 0)
			return false;

		SaveLayout layout = RommSaveLayout::forGame(source);
		if (!layout.valid)
			return false;

		job.path = source->getPath();
		job.name = source->getName();
		job.system = source->getSystem() != nullptr ? source->getSystem()->getName() : std::string();
		job.romId = romId;
		job.layout = layout;
		job.unit = RommSaveLayout::readLocal(layout);
		return true;
	}

	bool RommSaves::syncJobs(const std::vector<SaveJob>& jobs, ConflictPolicy policy, SaveConflict& conflict, std::string& message)
	{
		RommConfig config = RommConfig::load();
		if (!config.syncSaves || !config.isUsable())
			return false;

		std::unique_lock<std::mutex> syncLock(sSyncMutex);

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
					body += ",";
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
				body += ",";
			firstRom = false;
			body += std::to_string(id);
		}
		body += "],\"emulators\":[";

		bool firstEmulator = true;
		for (auto& emulator : emulators)
		{
			if (!firstEmulator)
				body += ",";
			firstEmulator = false;
			body += "\"" + Json::escape(emulator) + "\"";
		}
		body += "],\"restore_unlisted\":true}";

		RommClient client(config);
		HttpResult res = client.postJson("/api/sync/negotiate", body, &sCancel);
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
			if (sCancel)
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
			sPendingConflicts = conflict.count;
		else if (policy != ConflictPolicy::Skip)
			sPendingConflicts = 0;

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

	bool RommSaves::syncAll(std::string& message)
	{
		RommConfig config = RommConfig::load();
		if (!config.syncSaves || !config.isUsable())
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
		for (size_t first = 0; first < jobs.size(); first += MAX_ROMS)
		{
			size_t last = std::min(jobs.size(), first + MAX_ROMS);
			std::vector<SaveJob> chunk(jobs.cbegin() + first, jobs.cbegin() + last);

			SaveConflict conflict;
			std::string error;
			if (!syncJobs(chunk, ConflictPolicy::Skip, conflict, error))
			{
				ok = false;
				message = error;
				break;
			}

			if (allConflicts.empty() && !conflict.empty())
				allConflicts = conflict;
			else if (!conflict.empty())
				allConflicts.count += conflict.count;
		}

		if (allConflicts.empty())
			sPendingConflicts = 0;
		else
		{
			sPendingConflicts = allConflicts.count;
			std::string summary = std::to_string(allConflicts.count) + " " + _("SAVE CONFLICTS");
			setStatus(summary);
			message = summary;
		}

		return ok;
	}

	void RommSaves::startWorker(const std::function<void()>& work)
	{
		std::unique_lock<std::mutex> lock(sThreadMutex);
		if (sRunning)
			return;

		if (sThread.joinable())
			sThread.join();

		sCancel = false;
		sRunning = true;
		sThread = std::thread([work]
		    {
			work();
			sRunning = false; });
	}

	void RommSaves::afterGameAsync(FileData* game)
	{
		if (!isEnabled())
			return;

		SaveJob job;
		if (!prepare(game, job))
			return;

		startWorker([job]
		    {
			SaveConflict conflict;
			std::string message;
			syncJobs({ job }, ConflictPolicy::Skip, conflict, message); });
	}

	void RommSaves::syncAllAsync()
	{
		if (!isEnabled())
			return;

		startWorker([]
		    {
			std::string message;
			syncAll(message); });
	}

	void RommSaves::stop()
	{
		sCancel = true;

		std::thread worker;
		{
			std::unique_lock<std::mutex> lock(sThreadMutex);
			worker = std::move(sThread);
		}

		if (worker.joinable())
			worker.join();

		sRunning = false;
		sCancel = false;
	}

	bool RommSaves::isEnabled()
	{
		RommConfig config = RommConfig::load();
		return config.syncSaves && config.isUsable();
	}

	std::string RommSaves::getStatus()
	{
		std::unique_lock<std::mutex> lock(sStatusMutex);
		return sStatus;
	}

	size_t RommSaves::pendingConflicts()
	{
		return sPendingConflicts;
	}

	void RommSaves::markChecked(const std::string& path)
	{
		std::unique_lock<std::mutex> lock(sCheckedMutex);
		sChecked.insert(path);
	}

	bool RommSaves::consumeChecked(const std::string& path)
	{
		std::unique_lock<std::mutex> lock(sCheckedMutex);
		return sChecked.erase(path) > 0;
	}
}   // namespace Romm
