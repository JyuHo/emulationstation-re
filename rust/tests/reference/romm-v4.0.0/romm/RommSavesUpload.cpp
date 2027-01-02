// Uploads and removals of a save synchronization: a battery save is packed like the sync packs it,
// a state is read as a file, and the local copy is backed up before it is replaced or deleted.
#include "romm/RommSavesInternal.h"

#include "Log.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommSaveLayout.h"
#include "utils/FileSystemUtil.h"
#include "utils/TimeUtil.h"

#include <string>
#include <vector>

namespace Romm
{
	namespace SaveDetail
	{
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

		UploadResult uploadSave(RommClient& client, const SaveJob& job, const LocalRef& ref, long long sessionId, bool overwrite)
		{
			std::string bytes;
			if (ref.battery)
			{
				if (!RommSaveLayout::packSave(job.layout, job.unit, bytes))
					return UploadResult::Failed;
			}
			else
			{
				if (!Utils::FileSystem::exists(ref.path, false))
					return UploadResult::Failed;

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
			if (overwrite)
				path += "&overwrite=true";

			MultipartBody body;
			body.addFile("saveFile", ref.fileName, bytes);
			if (!ref.screenshot.empty() && Utils::FileSystem::exists(ref.screenshot, false))
				body.addFile("screenshotFile", Utils::FileSystem::getFileName(ref.screenshot), Romm::readBinaryFile(ref.screenshot));

			HttpResult res = client.postMultipart(path, body.finish(), body.boundary(), &cancel);
			if (!res.ok())
			{
				LOG(LogWarning) << "RomM: save upload failed for " << job.path << " (" << ref.slot << "): " << errorDetail(res);
				return res.status == 409 ? UploadResult::Refused : UploadResult::Failed;
			}

			LOG(LogInfo) << "RomM: save uploaded for " << job.path << " (" << ref.slot << ")";
			return UploadResult::Done;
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
	}   // namespace SaveDetail
}   // namespace Romm
