// Slots of a save synchronization: the battery save and the state files of the game become LocalRef
// entries, the references the negotiation sends and the operations look up by slot.
#include "romm/RommSavesInternal.h"

#include "LocaleES.h"
#include "Log.h"
#include "romm/RommClient.h"
#include "romm/RommSaveLayout.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"
#include "utils/md5.h"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace Romm
{
	namespace SaveDetail
	{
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
				ref.hash = job.unit.saveHash;   // v4.0.0 had the one of the archive, that RomM never compares with its own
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
	}   // namespace SaveDetail
}   // namespace Romm
