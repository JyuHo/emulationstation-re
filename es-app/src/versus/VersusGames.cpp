#include "versus/VersusGames.h"

#include "FileData.h"
#include "Log.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "es_rust.h"
#include "online/OnlineAvatar.h"
#include "online/OnlineKey.h"
#include "online/OnlineProfile.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "versus/VersusCartridges.h"
#include "versus/VersusMatch.h"
#include "versus/VersusProgram.h"

#include <algorithm>

using Utils::RustText::view;

namespace
{
	bool isArcade(SystemData* system)
	{
		return system->isGameSystem() && !system->isCollection() && system->getRootFolder() != nullptr &&
		    (system->hasPlatformId(PlatformIds::ARCADE) || system->hasPlatformId(PlatformIds::NEOGEO) || system->hasPlatformId(PlatformIds::NAOMI));
	}

}   // namespace

std::vector<std::shared_ptr<const Versus>> VersusGames::load()
{
	std::vector<std::shared_ptr<const Versus>> list;
	for (const std::string& file : Utils::FileSystem::getDirContent(ResourceManager::getInstance()->getResourcePath(":/versus")))
	{
		if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) != ".json")
			continue;

		std::string error;
		if (auto versus = Versus::read(Utils::FileSystem::readAllText(file), error))
			list.push_back(std::move(versus));
		else
			LOG(LogWarning) << "Versus: " << file << ": " << error;
	}
	std::ranges::sort(list, {}, [](const auto& versus)
	    { return versus->name; });
	return list;
}

static FileData* findArcadeGame(const Versus& versus)
{
	// The players do not all put their arcade games in the same system
	const auto names = versus.games();
	for (SystemData* system : SystemData::sSystemVector)
	{
		if (!isArcade(system))
			continue;
		for (FileData* file : system->getRootFolder()->getFilesRecursive(GAME))
			if (!file->isRemote() && std::ranges::find(names, Utils::FileSystem::getStem(file->getPath())) != names.cend())
				return file;
	}
	return nullptr;
}

FileData* VersusGames::findGame(const Versus& versus)
{
	return versus.cartridge.empty() ? findArcadeGame(versus) : VersusCartridges::find(versus);
}

std::shared_ptr<const Versus> VersusGames::find(const VersusRoom& room, FileData*& game)
{
	game = nullptr;
	for (const auto& versus : load())
	{
		const auto names = versus->games();
		if (std::ranges::find(names, room.game) == names.cend() && !versus->isCartridgeOf(room))
			continue;
		game = findGame(*versus);
		return versus;
	}
	return nullptr;
}

bool VersusGames::readPrints(const Versus& versus, FileData* game, EsVersusPrints& prints)
{
	const std::string core = VersusProgram::find(versus);
	const std::string path = game->getPath();
	return !core.empty() && es_versus_prints(view(path), view(core), &prints);
}

std::string VersusGames::playerName()
{
	const auto profile = OnlineProfile::load();
	return profile ? profile->name : Utils::String::trim(SystemConf::getInstance()->get("global.netplay.nickname"));
}

std::string VersusGames::hostName(const VersusCode& code, const EsVersusPrints& prints)
{
	std::string name;
	const std::string player = playerName();
	es_versus_host_name(view(player), view(code.text), prints, &name, Utils::RustText::append);
	return name;
}

std::string VersusGames::searchRequest(const Versus& versus, FileData* game, const std::vector<EsVersusRelay>& relays)
{
	const std::string core = VersusProgram::find(versus);
	const std::string path = game->getPath();
	const std::string name = playerName();
	const auto profile = OnlineProfile::load();
	const std::string key = profile ? OnlineKey::own() : "";
	const std::string avatar = profile ? OnlineAvatar::name(profile->avatar) : "";
	const EsVersusPlayer player = { view(name), view(key), view(avatar), static_cast<uint8_t>(profile ? profile->color : 0) };
	std::string request;
	if (!core.empty())
		es_versus_search(versus.get(), &player, view(path), view(core), relays.data(), relays.size(), &request, Utils::RustText::append);
	return request;
}
