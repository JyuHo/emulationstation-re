#include "GameLauncherFiles.h"

#include "catalog/CatalogInstaller.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <vector>

// The other one is with the folders of the emulators: GameLauncher.cpp
namespace GameLauncher
{
	std::string flycastFile()
	{
		std::vector<EsText> command;
		const auto installed = CatalogInstaller::loadInstalled().emulators;
		if (const auto item = installed.find("flycast"); item != installed.cend())
			for (const std::string& argument : item->second.command)
				command.push_back(Utils::RustText::view(argument));
		std::string file;
		es_find_flycast({ command.data(), command.size() }, &file, Utils::RustText::append);
		return file;
	}
}   // namespace GameLauncher
