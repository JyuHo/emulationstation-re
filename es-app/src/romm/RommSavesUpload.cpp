// Uploads and removals of a save synchronization: a battery save is packed like the sync packs it,
// a state is read as a file, and the local copy is backed up before it is replaced or deleted.
#include "romm/RommSavesInternal.h"

#include "Log.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"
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

			RommConfig config = RommConfig::load();
			std::string path;
			es_romm_save_upload_request(job.romId, Utils::RustText::view(ref.emulator), Utils::RustText::view(ref.slot), Utils::RustText::view(ref.hash), Utils::RustText::view(config.deviceId), sessionId, overwrite, &path, Utils::RustText::append);

			MultipartBody body;
			body.addFile("saveFile", ref.fileName, bytes);
			if (!ref.screenshot.empty() && Utils::FileSystem::exists(ref.screenshot, false))
				body.addFile("screenshotFile", Utils::FileSystem::getFileName(ref.screenshot), Romm::readBinaryFile(ref.screenshot));

			HttpResult res = client.postMultipart(path, body.finish(), body.boundary(), &cancel);
			const UploadResult result = static_cast<UploadResult>(es_romm_save_upload_result(res.ok(), res.status));
			if (result != UploadResult::Done)
			{
				LOG(LogWarning) << "RomM: save upload failed for " << job.path << " (" << ref.slot << "): " << errorDetail(res);
				return result;
			}

			LOG(LogInfo) << "RomM: save uploaded for " << job.path << " (" << ref.slot << ")";
			return result;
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
