// Puts a save that comes from the server in its place. An old save stays until the new one is whole, even if the disk
// is full, and no name of an archive can leave the folder of the save. The names are in Rust:
// rust/es-utils/src/romm_saves.rs.
#include "es_rust.h"
#include "romm/RommSaveLayout.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"
#include "utils/ZipFile.h"

#include <string>
#include <vector>

namespace Romm
{
	using namespace Utils::RustText;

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
			return !name.empty() && Utils::FileSystem::exists(downloaded, false) && Utils::FileSystem::renameFile(downloaded, Utils::FileSystem::combine(layout.saveDir, name), true);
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
			const std::string part = file + ".romm-part";
			if (!zip.extract(item, part, true) || !Utils::FileSystem::renameFile(part, file, true))
			{
				Utils::FileSystem::removeFile(part);
				return false;
			}
		}

		return true;
	}
}   // namespace Romm
