#include "catalog/CatalogSystemConfig.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

using Utils::RustText::append;
using Utils::RustText::view;
using Utils::RustText::views;

namespace catalog
{
	bool writeSystemConfigs(const Emulator& emulator, const InstalledItem& item, const SystemConfigPaths& paths, std::string* error)
	{
		const std::vector<EsText> systems = views(emulator.systems);
		const std::vector<EsText> command = views(item.command);
		const std::vector<EsText> roots = views(paths.roots);
		const EsSystemPaths places = { view(paths.configDir), view(paths.baseConfigPath), view(paths.gamesPath), { roots.data(), roots.size() } };

		std::string message;
		const bool isWritten = es_systems_install(view(emulator.id), { systems.data(), systems.size() }, { command.data(), command.size() }, &places, &message, append);
		if (error != nullptr)
			*error = message;
		return isWritten;
	}

	bool removeSystemConfigs(const std::string& emulatorId, const std::string& configDir, std::string* error)
	{
		std::string message;
		const bool isRemoved = es_systems_uninstall(view(emulatorId), view(configDir), &message, append);
		if (error != nullptr)
			*error = message;
		return isRemoved;
	}
}   // namespace catalog
