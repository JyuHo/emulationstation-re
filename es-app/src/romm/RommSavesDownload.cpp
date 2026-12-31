// Download of one save slot: the content is written to a partial file and renamed over the target,
// or unpacked by RommSaveLayout for a multi-file or folder save, keeping the local copy as backup.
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
#include "utils/StringUtil.h"

#include <cstring>
#include <string>
#include <vector>

namespace Romm
{
	namespace SaveDetail
	{
		std::string stateTarget(const SaveJob& job, const std::string& slot)
		{
			std::string name;
			es_romm_save_state_slot(Utils::RustText::view(slot), &name, Utils::RustText::append);
			if (name.empty())
				return "";

			return RommSaveLayout::stateFile(job.layout, name);
		}

		// A state is written next to its target and renamed; a battery save is placed by the save
		// layout, which unpacks a zip or a folder save. The backup runs first, so a failed download
		// never loses the local copy.
		bool downloadSave(RommClient& client, const SaveJob& job, const std::vector<LocalRef>& refs,
		    const std::string& slot, long long saveId, const std::string& fileName, long long sessionId, std::string& error)
		{
			const LocalRef* ref = findRef(refs, slot);
			const bool battery = es_romm_save_is_battery(Utils::RustText::view(slot));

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
				std::string path;
				es_romm_save_content_request(saveId, Utils::RustText::view(config.deviceId), sessionId, &path, Utils::RustText::append);

				HttpResult res = client.download(path, part, nullptr, &cancel);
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
			std::string path;
			es_romm_save_content_request(saveId, Utils::RustText::view(config.deviceId), sessionId, &path, Utils::RustText::append);

			HttpResult res = client.download(path, part, nullptr, &cancel);
			if (!res.ok())
			{
				Utils::FileSystem::removeFile(part);
				error = errorDetail(res);
				return false;
			}

			std::string shape;
			es_romm_save_download_shape(Utils::RustText::view(fileName), job.layout.saveIsFolder, &shape, Utils::RustText::append);

			if (!RommSaveLayout::placeSave(job.layout, part, shape, fileName))
			{
				Utils::FileSystem::removeFile(part);
				error = _("UNABLE TO WRITE THE SAVE");
				return false;
			}

			LOG(LogInfo) << "RomM: save downloaded for " << job.path << " (" << slot << ")";
			return true;
		}
	}   // namespace SaveDetail
}   // namespace Romm
