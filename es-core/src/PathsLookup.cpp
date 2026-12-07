#include "Paths.h"

#include "utils/FileSystemUtil.h"

// File lookups used by version/about metadata and by themes: system files are
// searched in the executable data dirs before the config dir, while an
// EmulationStation file also checks the resource bundle.
std::string Paths::findSystemFile(const std::string& fileName)
{
	std::vector<std::string> roots = { getConfigPath(), getEmulationStationPath() };
	roots.insert(roots.end(), getSystemConfigPaths().cbegin(), getSystemConfigPaths().cend());
	roots.insert(roots.end(), getSystemDataPaths().cbegin(), getSystemDataPaths().cend());

	for (const auto& root : roots)
	{
		if (root.empty())
			continue;

		std::string path = root + "/" + fileName;   // NOLINT
		if (Utils::FileSystem::exists(path))
			return path;
	}

	return std::string();
}

std::string Paths::findEmulationStationFile(const std::string& fileName)
{
	// Install files (version.info, about.info...): executable dir first, then the system data dirs
	std::vector<std::string> roots = { getEmulationStationPath() };
	roots.insert(roots.end(), getSystemDataPaths().cbegin(), getSystemDataPaths().cend());
	roots.push_back(getConfigPath());

	for (const auto& root : roots)
	{
		if (root.empty())
			continue;

		std::string path = root + "/" + fileName;   // NOLINT
		if (Utils::FileSystem::exists(path))
			return path;
	}

	return std::string();
}
