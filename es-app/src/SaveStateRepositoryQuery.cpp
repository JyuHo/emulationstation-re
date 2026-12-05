#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"

#include <algorithm>
#include <vector>

bool SaveStateRepository::hasSaveStates(FileData* game)
{
	if (mStates.empty() || game->getSourceFileData()->getSystem() != mSystem)
		return false;

	for (const auto& rs : SaveStateConfigFile::getSaveStateConfigs(mSystem))
	{
		const std::string name = rs->getGameKey(game);
		if (!name.empty() && mStates.find(name) != mStates.cend())
			return true;
	}

	return false;
}
std::vector<SaveState*> SaveStateRepository::getSaveStates(FileData* game, const std::shared_ptr<SaveStateConfig>& config)
{
	if (isEnabled(game) && game->getSourceFileData()->getSystem() == mSystem)
	{
		std::vector<SaveState*> ret;

		for (const auto& rs : SaveStateConfigFile::getSaveStateConfigs(mSystem))
		{
			if (config != nullptr && !config->equals(rs))
				continue;

			std::string name = rs->getGameKey(game);
			if (name.empty())
				continue;

			auto it = mStates.find(name);
			if (it != mStates.cend())
			{
				for (auto item : it->second)
					if (rs->equals(item->config))
						ret.push_back(item);
			}
		}

		return ret;
	}

	return std::vector<SaveState*>();
}

bool SaveStateRepository::isEnabled(FileData* game)
{
	auto system = game->getSourceFileData()->getSystem();

	if (system->hasPlatformId(PlatformIds::IMAGEVIEWER))
		return false;

	// Should we really keep this flag ?
	// if (!game->isFeatureSupported(EmulatorFeatures::autosave))
	//	 return false;

	return SaveStateConfigFile::getSaveStateConfigs(system).size() != 0;
}
