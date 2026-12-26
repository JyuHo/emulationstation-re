// Archive side of a RomM save: the packer writes a stored zip that is always the same for the same files, so that they
// always give the same hash. The format is in Rust: rust/es-utils/src/romm_saves.rs.
#include "es_rust.h"
#include "romm/RommSaveLayout.h"
#include "romm/RommSaveLayoutInternal.h"

#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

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
			// An empty save must not take the place of the one of the server: readLocal takes no empty file
			return es_romm_save_read(view(unit.saveFiles[0]), &bytes, append) && !bytes.empty();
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
