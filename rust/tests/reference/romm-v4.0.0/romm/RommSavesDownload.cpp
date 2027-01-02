// Download of one save slot: the content is written to a partial file and renamed over the target,
// or unpacked by RommSaveLayout for a multi-file or folder save, keeping the local copy as backup.
#include "romm/RommSavesInternal.h"

#include "Log.h"
#include "HttpReq.h"
#include "LocaleES.h"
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
			if (slot.size() <= strlen(STATE_SLOT))
				return "";

			return RommSaveLayout::stateFile(job.layout, slot.substr(strlen(STATE_SLOT)));
		}

		// A state is written next to its target and renamed; a battery save is placed by the save
		// layout, which unpacks a zip or a folder save. The backup runs first, so a failed download
		// never loses the local copy.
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
			std::string path = "/api/saves/" + std::to_string(saveId) + "/content";
			if (!config.deviceId.empty())
				path += "?device_id=" + HttpReq::urlEncode(config.deviceId);
			if (sessionId > 0)
				path += (path.find('?') == std::string::npos ? "?" : "&") + std::string("session_id=") + std::to_string(sessionId);

			HttpResult res = client.download(path, part, nullptr, &cancel);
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

			Utils::FileSystem::removeFile(part);   // v4.0.0 left the archive there
			LOG(LogInfo) << "RomM: save downloaded for " << job.path << " (" << slot << ")";
			return true;
		}
	}   // namespace SaveDetail
}   // namespace Romm
