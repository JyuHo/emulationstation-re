// The shortcut in the games folder that opens an installed emulator with the settings of ES.
#include "catalog/CatalogInstallerUtils.h"

#include "Log.h"
#include "Paths.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

namespace CatalogInstallerUtils
{
	void writeEmulatorShortcut(const catalog::Emulator& emulator, const catalog::InstalledItem& item)
	{
		using Utils::RustText::view;
		const std::string games = Paths::getRomsPath();
		const std::string configs = Paths::getConfigPath() + "/emulators";
		const std::string saves = Paths::getSavesPath();
		const std::string cache = Paths::getCachePath();
		const std::string bios = Paths::getBiosPath();
		const EsEmulatorShortcutPlaces places{ view(games), view(configs), view(saves), view(cache), view(bios) };
		const std::vector<EsText> command = Utils::RustText::views(item.command);
		std::string error;
		if (!es_emulator_shortcut_install(view(emulator.id), view(emulator.name), { command.data(), command.size() }, &places, &error, Utils::RustText::append))
			LOG(LogWarning) << "Catalog: " << emulator.name << " is installed, but its shortcut could not be written: " << error;
	}
}   // namespace CatalogInstallerUtils
