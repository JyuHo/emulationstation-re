// Archive side of a RomM save: the packer writes a stored zip that is always the same for the same files, so that they
// always give the same hash, and the placer extracts an archive without letting a name escape the save folder. The
// format and the names are in Rust: rust/es-utils/src/romm_saves.rs.
#include "es_rust.h"
#include "romm/RommSaveLayout.h"
#include "romm/RommSaveLayoutInternal.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"
#include "utils/ZipFile.h"

#include <string>
#include <vector>

namespace Romm
{
	using namespace Utils::RustText;

	bool RommSaveLayout::packSave(const SaveLayout& layout, const LocalSaveUnit& unit, std::string& bytes)
	{
		bytes.clear();
		if (!unit.hasSave())
			return false;

		if (unit.saveFiles.size() == 1 && !layout.saveIsFolder)
		{
			bytes = readBinaryFile(unit.saveFiles[0]);
			return !bytes.empty();   // readLocal takes no empty file: this one cannot be read
		}

		const auto members = detail::saveMembers(layout, unit);
		std::vector<EsText> names;
		std::vector<EsText> paths;
		for (const auto& [name, path] : members)
		{
			names.push_back(view(name));
			paths.push_back(view(path));
		}
		return es_romm_save_pack({ names.data(), names.size() }, { paths.data(), paths.size() }, &bytes, append);
	}

	// The file of the save for a file of the server, or an empty text if it has no place
	static std::string localName(const SaveLayout& layout, const std::string& name, bool inArchive)
	{
		const std::vector<EsText> extensions = views(layout.saveExtensions);
		const EsRommSave save{ view(layout.saveStem), { extensions.data(), extensions.size() }, layout.saveIsFolder };
		std::string file;
		es_romm_save_name(&save, view(name), inArchive, &file, append);
		return file;
	}

	bool RommSaveLayout::placeSave(const SaveLayout& layout, const std::string& downloaded, const std::string& shape, const std::string& serverFileName)
	{
		if (!layout.hasSave())
			return false;

		Utils::FileSystem::createDirectory(layout.saveDir);

		if (shape == "SINGLE" || shape.empty())
		{
			const std::string name = localName(layout, serverFileName, false);
			// It replaces the old save, that stays if this fails
			return !name.empty() && Utils::FileSystem::renameFile(downloaded, Utils::FileSystem::combine(layout.saveDir, name), true);
		}

		Utils::Zip::ZipFile zip;
		if (!zip.load(downloaded))
			return false;

		const std::string root = layout.saveIsFolder ? Utils::FileSystem::combine(layout.saveDir, layout.saveStem) : layout.saveDir;
		Utils::FileSystem::createDirectory(root);

		for (const std::string& item : zip.namelist())
		{
			const std::string name = localName(layout, item, true);
			if (name.empty())
				continue;

			const std::string file = Utils::FileSystem::combine(root, name);
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(file));
			if (!zip.extract(item, file, true))
				return false;
		}

		return true;
	}

	void RommSaveLayout::backup(const SaveLayout& layout, const LocalSaveUnit& unit, const std::string& dir)
	{
		(void)layout;
		if (unit.empty())
			return;

		Utils::FileSystem::createDirectory(dir);

		std::vector<std::string> files = unit.saveFiles;
		for (auto& state : unit.states)
		{
			files.push_back(state.second.path);
			if (!state.second.screenshot.empty())
				files.push_back(state.second.screenshot);
		}

		for (auto& file : files)
			Utils::FileSystem::copyFile(file, Utils::FileSystem::combine(dir, Utils::FileSystem::getFileName(file)));
	}
}   // namespace Romm
