// Local side of a RomM save: the files of the save and the states of the game are read from disk,
// hashed the way RomM hashes them, and described by a LocalSaveUnit the sync compares and uploads.
#include "romm/RommSaveLayout.h"
#include "romm/RommSaveLayoutInternal.h"

#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "SaveStateConfigFile.h"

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
		return es_romm_save_is_foreign_copy(Utils::RustText::view(fileName));
	}

	namespace detail
	{
		// (name in the zip, file path)
		std::vector<std::pair<std::string, std::string>> saveMembers(const SaveLayout& layout, const LocalSaveUnit& unit)
		{
			using Utils::RustText::text;
			using Utils::RustText::view;
			const std::string root = layout.saveIsFolder ? Utils::FileSystem::combine(layout.saveDir, layout.saveStem) : layout.saveDir;
			std::vector<EsText> files;
			files.reserve(unit.saveFiles.size());
			for (const auto& file : unit.saveFiles)
				files.push_back(view(file));

			std::vector<std::pair<std::string, std::string>> members;
			members.reserve(unit.saveFiles.size());
			es_romm_save_members(view(root), { files.data(), files.size() }, &members, [](void* out, EsText name, EsText path)
			    { static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->emplace_back(text(name), text(path)); });
			return members;
		}

		// RomM's hash of a zip: md5 of the "name:md5" lines of its files, sorted by name
		static std::string zipContentHash(std::vector<std::pair<std::string, std::string>> members)
		{
			using Utils::RustText::view;
			std::vector<EsText> names;
			std::vector<EsText> paths;
			names.reserve(members.size());
			paths.reserve(members.size());
			for (const auto& member : members)
			{
				names.push_back(view(member.first));
				paths.push_back(view(member.second));
			}
			std::string hash;
			es_romm_save_zip_hash({ names.data(), names.size() }, { paths.data(), paths.size() }, &hash, Utils::RustText::append);
			return hash;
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

			std::string shape;
			es_romm_save_local_shape(unit.saveFiles.size(), layout.saveIsFolder, &shape, Utils::RustText::append);
			unit.saveShape = shape;
			if (unit.saveFiles.size() == 1 && !layout.saveIsFolder)
				unit.saveHash = md5OfFile(unit.saveFiles[0]);
			else if (!unit.saveFiles.empty())
				unit.saveHash = detail::zipContentHash(detail::saveMembers(layout, unit));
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
