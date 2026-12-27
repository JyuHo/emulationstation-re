// Looks for the files that add to es_systems.cfg and to es_features.cfg.
//
// The folder of the user comes first, then the one of the program, then those of the computer.
#include "SystemConfigAdditions.h"

#include "es_rust_system_files.h"
#include "Paths.h"
#include "Settings.h"
#include "utils/RustText.h"

namespace SystemConfigFile
{
	std::vector<std::string> findAdditions(const std::string& prefix)
	{
		std::vector<EsText> folders = { Utils::RustText::view(Paths::getConfigPath()), Utils::RustText::view(Paths::getEmulationStationPath()) };
		for (const auto* paths : { &Paths::getSystemConfigPaths(), &Paths::getSystemDataPaths() })
			for (const auto& path : *paths)
				folders.push_back(Utils::RustText::view(path));

		std::vector<std::string> files;
		es_system_additions({ folders.data(), folders.size() }, Utils::RustText::view(prefix), Settings::UseFileCache(), &files, Utils::RustText::addItem);
		return files;
	}
}   // namespace SystemConfigFile
