#include "catalog/CatalogInstaller.h"
#include "catalog/CatalogInstallerUtils.h"

#include "Log.h"
#include "Paths.h"
#include "es_rust_moved_emulators.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"

using namespace catalog;
using Utils::RustText::view;

void CatalogInstaller::followMovedFolder()
{
	Installed installed = Installed::parse(Utils::FileSystem::readAllText(installedPath()));
	const auto before = installed.emulators;
	installed.moveTo(emulatorsPath());

	bool isMoved = false;
	for (const auto& [id, item] : installed.emulators)
	{
		if (item.path == before.at(id).path)
			continue;

		isMoved = true;
		LOG(LogInfo) << "Catalog: " << id << " is now in " << item.path;
		const std::vector<EsText> command = Utils::RustText::views(item.command);
		std::string error;
		if (!es_systems_follow(view(id), { command.data(), command.size() }, view(Paths::getConfigPath()), &error, Utils::RustText::append))
		{
			LOG(LogError) << "Catalog: es_systems_*.cfg keep the old path of " << id << ": " << error;
			return;   // not noted as done: ES tries again the next time
		}
	}
	if (isMoved)
		saveInstalled(installed);
}
