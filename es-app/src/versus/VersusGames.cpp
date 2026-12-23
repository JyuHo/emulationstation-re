#include "versus/VersusGames.h"

#include "FileData.h"
#include "GameLauncher.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <chrono>
#include <thread>

using Utils::RustText::view;

namespace
{
	bool isArcade(SystemData* system)
	{
		return system->isGameSystem() && !system->isCollection() && system->getRootFolder() != nullptr &&
		    (system->hasPlatformId(PlatformIds::ARCADE) || system->hasPlatformId(PlatformIds::NEOGEO));
	}

	// Asks the lobby of RetroArch. In HTTP, as RetroArch itself: the lobby does not always answer in HTTPS. What it says is
	// public, and nothing secret is sent. Empty when it does not answer.
	std::string askLobby(const std::string& url, std::string& error)
	{
		constexpr auto patience = std::chrono::seconds(15);

		HttpReq request(url);
		const auto end = std::chrono::steady_clock::now() + patience;
		while (request.status() == HttpReq::REQ_IN_PROGRESS && std::chrono::steady_clock::now() < end)
			std::this_thread::sleep_for(std::chrono::milliseconds(5));

		if (request.status() == HttpReq::REQ_SUCCESS)
			return request.getContent();

		error = _("The public list of RetroArch does not answer. Try again later, or play on the same network.");
		LOG(LogWarning) << "Versus: " << url << ": " << request.getErrorMsg();
		return "";
	}

	std::string readLobby(std::string& error)
	{
		const std::string url = SystemConf::getInstance()->get("global.netplay.lobby");
		return askLobby(url.empty() ? "http://lobby.libretro.com/list/" : url, error);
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

FileData* VersusGames::findGame(const Versus& versus)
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

std::shared_ptr<const Versus> VersusGames::find(const std::string& file, FileData*& game)
{
	game = nullptr;
	for (const auto& versus : load())
	{
		const auto names = versus->games();
		if (std::ranges::find(names, file) == names.cend())
			continue;
		game = findGame(*versus);
		return versus;
	}
	return nullptr;
}

bool VersusGames::readPrints(const Versus& versus, FileData* game, EsVersusPrints& prints)
{
	const std::string core = GameLauncher::coreFile(versus.core);
	const std::string path = game->getPath();
	return !core.empty() && es_versus_prints(view(path), view(core), &prints);
}

std::string VersusGames::playerName()
{
	return Utils::String::trim(SystemConf::getInstance()->get("global.netplay.nickname"));
}

std::string VersusGames::hostName(const VersusCode& code, const EsVersusPrints& prints)
{
	std::string name;
	const std::string player = playerName();
	es_versus_host_name(view(player), view(code.text), prints, &name, Utils::RustText::append);
	return name;
}

std::optional<VersusRoom> VersusGames::findRoom(const VersusCode& code, std::string& error)
{
	if (auto room = VersusRoom::findNear(code))
		return room;

	const std::string lobby = readLobby(error);
	if (lobby.empty())
		return std::nullopt;

	bool isReadable = false;
	auto room = VersusRoom::findInLobby(lobby, code, isReadable);
	if (!isReadable)
		error = _("The list of the matches cannot be read");
	else if (!room)
		error = _("There is no match with this code. Your friend must start the game first, then wait a few seconds.");
	return room;
}

std::optional<std::string> VersusGames::findRelay(std::string& error)
{
	const std::string name = SystemConf::getInstance()->get("global.netplay.relay");
	if (name.empty() || name == "none")
		return "";
	if (name == "custom")
		return SystemConf::getInstance()->get("global.netplay.customserver");

	const std::string answer = askLobby("http://lobby.libretro.com/tunnel?name=" + HttpReq::urlEncode(name), error);
	if (answer.empty())
		return std::nullopt;
	std::string relay = readVersusRelay(answer);
	if (!relay.empty())
		return relay;
	error = _("This relay does not answer. Choose another one:") + " " + name;
	return std::nullopt;
}
