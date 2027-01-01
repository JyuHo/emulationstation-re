// Local side of a RomM save: the files of the save and the states of the game are read from disk,
// hashed the way RomM hashes them, and described by a LocalSaveUnit the sync compares and uploads.
#include "romm/RommSaveLayout.h"
#include "romm/RommSaveLayoutInternal.h"

#include "es_rust.h"
#include "es_rust_romm_save_local.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "SaveStateConfigFile.h"

#include <string>
#include <utility>
#include <vector>

namespace Romm
{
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
	}   // namespace detail

	namespace
	{
		bool matchSlot(void* context, EsText fileName, int32_t* slot, void* out, EsAppend append) noexcept
		{
			const auto& layout = *static_cast<const SaveLayout*>(context);
			std::string rom;
			int slotValue = -1;
			if (!layout.states->matchSlotFile(Utils::RustText::text(fileName), rom, slotValue))
				return false;
			*slot = slotValue;
			append(out, reinterpret_cast<const uint8_t*>(rom.data()), rom.size());
			return true;
		}

		bool matchAuto(void* context, EsText fileName, void* out, EsAppend append) noexcept
		{
			const auto& layout = *static_cast<const SaveLayout*>(context);
			std::string rom;
			if (!layout.states->matchAutoFile(Utils::RustText::text(fileName), rom))
				return false;
			append(out, reinterpret_cast<const uint8_t*>(rom.data()), rom.size());
			return true;
		}

		uint64_t fileSize(void* /*context*/, EsText path) noexcept
		{
			return Utils::FileSystem::getFileSize(Utils::RustText::text(path));
		}

		bool fileExists(void* /*context*/, EsText path) noexcept
		{
			return Utils::FileSystem::exists(Utils::RustText::text(path));
		}

		void addState(void* out, const EsRommLocalState* state) noexcept
		{
			auto& unit = *static_cast<LocalSaveUnit*>(out);
			LocalState local;
			local.slot = Utils::RustText::text(state->slot);
			local.path = Utils::RustText::text(state->path);
			local.screenshot = Utils::RustText::text(state->screenshot);
			local.hash = Utils::RustText::text(state->hash);
			unit.states[local.slot] = std::move(local);
		}
	}   // namespace

	LocalSaveUnit RommSaveLayout::readLocal(const SaveLayout& layout)
	{
		using Utils::RustText::addItem;
		using Utils::RustText::append;
		using Utils::RustText::view;
		using Utils::RustText::views;

		LocalSaveUnit unit;

		if (layout.hasSave())
		{
			std::vector<EsRommSaveLocalFile> entries;
			std::vector<std::string> paths;
			if (layout.saveIsFolder)
			{
				std::string folder = Utils::FileSystem::combine(layout.saveDir, layout.saveStem);
				if (Utils::FileSystem::isDirectory(folder))
				{
					auto content = Utils::FileSystem::getDirContent(folder, true);
					paths.reserve(content.size());
					entries.reserve(content.size());
					for (auto& file : content)
					{
						const bool isFolder = Utils::FileSystem::isDirectory(file);
						paths.push_back(file);
						entries.push_back({ view(paths.back()), isFolder, false, 0 });
					}
				}
			}
			else
			{
				paths.reserve(layout.saveExtensions.size());
				entries.reserve(layout.saveExtensions.size());
				for (auto& ext : layout.saveExtensions)
				{
					std::string file = Utils::FileSystem::combine(layout.saveDir, layout.saveStem + ext);
					const bool isFile = Utils::FileSystem::isRegularFile(file);
					const uint64_t size = isFile ? Utils::FileSystem::getFileSize(file) : 0;
					paths.push_back(std::move(file));
					entries.push_back({ view(paths.back()), false, isFile, size });
				}
			}

			es_romm_save_local_files(layout.saveIsFolder, entries.data(), entries.size(), &unit.saveFiles, addItem);

			std::string shape;
			es_romm_save_local_shape(unit.saveFiles.size(), layout.saveIsFolder, &shape, append);
			unit.saveShape = shape;
			const std::vector<EsText> files = views(unit.saveFiles);
			es_romm_save_local_hash(view(layout.saveDir), view(layout.saveStem), layout.saveIsFolder, { files.data(), files.size() }, &unit.saveHash, append);
		}

		if (layout.hasStates() && Utils::FileSystem::isDirectory(layout.statesDir))
		{
			const auto stateFiles = Utils::FileSystem::getDirectoryFiles(layout.statesDir);
			std::vector<EsRommSaveStateEntry> entries;
			entries.reserve(stateFiles.size());
			for (const auto& file : stateFiles)
				entries.push_back({ view(file.path), file.hidden, file.directory });

			const EsRommSaveStatePatterns patterns{ view(layout.statesDir), view(layout.states->image), view(layout.states->autosave_image),
				view(layout.states->file), view(layout.states->autosave_file), view(layout.statesRomName) };
			const EsRommSaveStateHost host{ const_cast<SaveLayout*>(&layout), matchSlot, matchAuto, fileSize, fileExists };
			es_romm_save_local_states(&patterns, entries.data(), entries.size(), &host, &unit, addState);
		}

		return unit;
	}

}   // namespace Romm
