// Slots of a save synchronization: the battery save and the state files of the game become LocalRef
// entries, the references the negotiation sends and the operations look up by slot.
#include "romm/RommSavesInternal.h"

#include "LocaleES.h"
#include "Log.h"
#include "romm/RommClient.h"
#include "romm/RommSaveLayout.h"
#include "utils/FileSystemUtil.h"
#include "es_rust.h"
#include "utils/RustText.h"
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
			std::string iso;
			es_romm_utc(static_cast<int64_t>(t), &iso, Utils::RustText::append);
			return iso;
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
				es_romm_save_battery_slot(&ref.slot, Utils::RustText::append);
				ref.emulator = job.layout.emulator;
				ref.hash = md5Bytes(bytes);
				ref.size = (long long)bytes.size();
				const std::string firstFile = job.unit.saveFiles.empty() ? "" : job.unit.saveFiles[0];
				es_romm_save_battery_name(Utils::RustText::view(firstFile), job.unit.saveFiles.size(), layout.saveIsFolder,
				    Utils::RustText::view(layout.saveStem), &ref.fileName, Utils::RustText::append);

				time_t newest = 0;
				for (auto& file : job.unit.saveFiles)
					newest = std::max(newest, fileTime(file));
				ref.updatedAt = isoUtc(newest);
				refs.push_back(ref);
			}

			for (auto& state : job.unit.states)
			{
				LocalRef ref;
				es_romm_save_state_slot_id(Utils::RustText::view(state.first), &ref.slot, Utils::RustText::append);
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
	}   // namespace SaveDetail
}   // namespace Romm
