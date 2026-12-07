// Local side of a RomM save: the files of the save and the states of the game are read from disk,
// hashed the way RomM hashes them, and described by a LocalSaveUnit the sync compares and uploads.
#include "romm/RommSaveLayout.h"
#include "romm/RommSaveLayoutInternal.h"

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "SaveStateConfigFile.h"
#include "utils/md5.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace Romm
{
	static std::string md5OfFile(const std::string& path)
	{
		return Utils::String::toLower(Utils::FileSystem::getFileMd5(path));
	}

	// Other sync tools' leftovers
	static bool isForeignCopy(const std::string& fileName)
	{
		return fileName.find(".sync-conflict-") != std::string::npos || Utils::String::endsWith(fileName, ".tmp") || Utils::String::endsWith(fileName, ".romm-part");
	}

	namespace detail
	{
		// (name in the zip, file path)
		std::vector<std::pair<std::string, std::string>> saveMembers(const SaveLayout& layout, const LocalSaveUnit& unit)
		{
			std::string root = layout.saveIsFolder ? Utils::FileSystem::combine(layout.saveDir, layout.saveStem) : layout.saveDir;
			std::vector<std::pair<std::string, std::string>> members;
			for (auto& file : unit.saveFiles)
			{
				std::string relative = Utils::FileSystem::createRelativePath(file, root, false);
				if (Utils::String::startsWith(relative, "./"))
					relative = relative.substr(2);

				members.push_back(std::make_pair(relative, file));
			}
			return members;
		}

		// RomM's hash of a zip: md5 of the "name:md5" lines of its files, sorted by name
		static std::string zipContentHash(std::vector<std::pair<std::string, std::string>> members)
		{
			std::sort(members.begin(), members.end());
			std::string lines;
			for (auto& member : members)
				lines += (lines.empty() ? "" : "\n") + member.first + ":" + md5OfFile(member.second);
			return MD5(lines).hexdigest();
		}
	}   // namespace detail

	LocalSaveUnit RommSaveLayout::readLocal(const SaveLayout& layout)
	{
		LocalSaveUnit unit;

		if (layout.hasSave())
		{
			if (layout.saveIsFolder)
			{
				std::string folder = Utils::FileSystem::combine(layout.saveDir, layout.saveStem);
				if (Utils::FileSystem::isDirectory(folder))
					for (auto& file : Utils::FileSystem::getDirContent(folder, true))
						if (!Utils::FileSystem::isDirectory(file) && !isForeignCopy(Utils::FileSystem::getFileName(file)))
							unit.saveFiles.push_back(file);
			}
			else
			{
				for (auto& ext : layout.saveExtensions)
				{
					std::string file = Utils::FileSystem::combine(layout.saveDir, layout.saveStem + ext);
					if (Utils::FileSystem::isRegularFile(file) && Utils::FileSystem::getFileSize(file) > 0)
						unit.saveFiles.push_back(file);
				}
			}

			std::sort(unit.saveFiles.begin(), unit.saveFiles.end());

			if (unit.saveFiles.size() == 1 && !layout.saveIsFolder)
			{
				unit.saveShape = "SINGLE";
				unit.saveHash = md5OfFile(unit.saveFiles[0]);
			}
			else if (!unit.saveFiles.empty())
			{
				unit.saveShape = layout.saveIsFolder ? "FOLDER" : "MULTI";
				unit.saveHash = detail::zipContentHash(detail::saveMembers(layout, unit));
			}
		}

		if (layout.hasStates() && Utils::FileSystem::isDirectory(layout.statesDir))
		{
			for (auto& file : Utils::FileSystem::getDirectoryFiles(layout.statesDir))
			{
				if (file.hidden || file.directory)
					continue;

				std::string fileName = Utils::FileSystem::getFileName(file.path);
				if (isForeignCopy(fileName))
					continue;

				std::string rom;
				int slot = -1;
				std::string slotName;
				if (layout.states->matchSlotFile(fileName, rom, slot))
					slotName = std::to_string(slot);
				else if (layout.states->matchAutoFile(fileName, rom))
					slotName = "auto";
				else
					continue;

				if (rom != layout.statesRomName || Utils::FileSystem::getFileSize(file.path) <= 0)
					continue;

				LocalState state;
				state.slot = slotName;
				state.path = file.path;
				state.hash = md5OfFile(file.path);

				std::string screenshot = stateScreenshot(layout, slotName);
				if (Utils::FileSystem::exists(screenshot))
					state.screenshot = screenshot;
				else if (Utils::FileSystem::exists(file.path + ".png"))
					state.screenshot = file.path + ".png";

				unit.states[slotName] = state;
			}
		}

		return unit;
	}

}   // namespace Romm
