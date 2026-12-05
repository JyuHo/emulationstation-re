#include "SaveStateConfigFile.h"
#include "SystemData.h"

#include <algorithm>
#include <map>
#include <vector>

static std::map<std::string, std::vector<std::shared_ptr<SaveStateConfig>>> _cache;

namespace
{
	// Layouts ES knows without an es_savestates.cfg entry for the emulator.
	struct BuiltinSaveStateConfig
	{
		const char* emulator;
		std::shared_ptr<SaveStateConfig> (*create)();
	};

	constexpr BuiltinSaveStateConfig builtinSaveStateConfigs[] = {
		{ "pcsx2", &SaveStateConfig::Pcsx2 },
		{ "dolphin", &SaveStateConfig::Dolphin },
		{ "duckstation", &SaveStateConfig::DuckStation },
		{ "ppsspp", &SaveStateConfig::Psp },
		{ "mupen64plus", &SaveStateConfig::N64 },
		{ "mupen64plus", &SaveStateConfig::N64Name },
		{ "azahar", &SaveStateConfig::Azahar },
	};

	constexpr size_t builtinSaveStateConfigCount = sizeof(builtinSaveStateConfigs) / sizeof(builtinSaveStateConfigs[0]);
}   // namespace

std::vector<std::shared_ptr<SaveStateConfig>> SaveStateConfigFile::getSaveStateConfigs(SystemData* system)
{
	auto it = _cache.find(system->getName());
	if (it != _cache.cend())
		return it->second;

	std::vector<std::shared_ptr<SaveStateConfig>> ret;

	if (!isEnabled())
	{
		ret.push_back(SaveStateConfig::Default());

		for (const EmulatorData& emul : system->getEmulators())
			for (const BuiltinSaveStateConfig& config : builtinSaveStateConfigs)
				if (emul.name == config.emulator)
					ret.push_back(config.create());

		_cache.insert(std::pair<std::string, std::vector<std::shared_ptr<SaveStateConfig>>>(system->getName(), ret));
		return ret;
	}

	auto systemName = system->getName();
	auto defaultEmulator = system->getDefaultEmulator();
	auto defaultCore = system->getDefaultCore();

	bool hasBuiltin[builtinSaveStateConfigCount] = {};

	for (const EmulatorData& emul : system->getEmulators())
	{
		auto pInfo = Instance()->getSaveStateConfig(emul.name);
		for (size_t i = 0; i < builtinSaveStateConfigCount; ++i)
			if (emul.name == builtinSaveStateConfigs[i].emulator)
				hasBuiltin[i] = true;

		if (pInfo == nullptr || !pInfo->enabled)
			continue;

		bool splittedCores = pInfo->directory.find("{{core}}") != std::string::npos;

		if (emul.cores.size() == 0 || !splittedCores)
		{
			if (!pInfo->defaultCoreDirectory.empty())
			{
				auto copy = std::make_shared<SaveStateConfig>(*pInfo);
				copy->directory = pInfo->defaultCoreDirectory;
				ret.push_back(copy);
			}
			else
				ret.push_back(pInfo);

			continue;
		}

		for (const CoreData& core : emul.cores)
		{
			auto coreConf = std::find_if(pInfo->coreConfigs.cbegin(), pInfo->coreConfigs.cend(), [core, systemName](const SaveStateCoreConfig& x)
			    { return x.name == core.name && x.system == systemName; });
			if (coreConf == pInfo->coreConfigs.cend())
				coreConf = std::find_if(pInfo->coreConfigs.cbegin(), pInfo->coreConfigs.cend(), [core, systemName](const SaveStateCoreConfig& x)
				    { return x.name == core.name; });

			if (coreConf != pInfo->coreConfigs.cend() && !coreConf->enabled)
				continue;

			auto copy = std::make_shared<SaveStateConfig>(*pInfo);
			copy->core = core.name;

			if (coreConf != pInfo->coreConfigs.cend() && !coreConf->directory.empty())
				copy->directory = coreConf->directory;
			else if (!pInfo->defaultCoreDirectory.empty() && emul.name == defaultEmulator && core.name == defaultCore)
				copy->directory = pInfo->defaultCoreDirectory;

			ret.push_back(copy);
		}
	}

	// A user es_savestates.cfg may only describe RetroArch. Keep the built-in
	// layouts available when the user did not define (or explicitly disable)
	// those emulators.
	auto explicitlyConfigured = [](const std::string& emulator)
	{
		return Instance()->mSaveStateConfigs.find(emulator) != Instance()->mSaveStateConfigs.cend();
	};

	for (size_t i = 0; i < builtinSaveStateConfigCount; ++i)
		if (hasBuiltin[i] && !explicitlyConfigured(builtinSaveStateConfigs[i].emulator))
			ret.push_back(builtinSaveStateConfigs[i].create());

	_cache.insert(std::pair<std::string, std::vector<std::shared_ptr<SaveStateConfig>>>(system->getName(), ret));
	return ret;
}