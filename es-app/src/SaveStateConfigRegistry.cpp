#include "SaveStateConfigFile.h"
#include "SaveStateLayouts.h"
#include "SystemData.h"

#include <map>
#include <vector>

static std::map<std::string, std::vector<std::shared_ptr<SaveStateConfig>>> _cache;

std::vector<std::shared_ptr<SaveStateConfig>> SaveStateConfigFile::getSaveStateConfigs(SystemData* system)
{
	auto it = _cache.find(system->getName());
	if (it != _cache.cend())
		return it->second;

	SaveStateLayouts::System data = { system->getName(), system->getDefaultEmulator(), system->getDefaultCore(), {} };
	for (const EmulatorData& emulator : system->getEmulators())
	{
		SaveStateLayouts::Emulator item = { emulator.name, {} };
		for (const CoreData& core : emulator.cores)
			item.cores.push_back(core.name);
		data.emulators.push_back(item);
	}

	return _cache[system->getName()] = SaveStateLayouts::read(data, Instance()->mLayouts);
}
