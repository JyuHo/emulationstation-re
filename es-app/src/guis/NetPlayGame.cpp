// Finds the file of a game of the lobby: by its checksum, else by its name in the systems that have its core. The names
// are compared in Rust: rust/es-utils/src/netplay_games.rs
#include "guis/NetPlayGame.h"

#include "FileData.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <functional>
#include <future>
#include <vector>

using Utils::RustText::text;
using Utils::RustText::view;

std::string netPlayCore(const std::string& lobbyName)
{
	std::string core;
	es_netplay_core(view(lobbyName), &core, Utils::RustText::append);
	return core;
}

static bool hasCore(SystemData* system, const std::string& core)
{
	std::vector<EsText> names;
	for (const auto& emulator : system->getEmulators())
		for (const auto& known : emulator.cores)
			names.push_back(view(known.name));
	return es_netplay_has_core(view(core), { names.data(), names.size() });
}

// Searches the systems at the same time. The first one that has the game wins.
static FileData* find(const std::vector<SystemData*>& systems, const std::function<bool(FileData*)>& isGame)
{
	std::vector<std::future<FileData*>> searches;
	for (auto system : systems)
		searches.push_back(std::async(std::launch::async, [system, &isGame]() -> FileData*
		    {
			const auto files = system->getRootFolder()->getFilesRecursive(GAME, false, system);
			const auto found = std::find_if(files.cbegin(), files.cend(), [&isGame](FileData* file)
			    { return !file->isRemote() && isGame(file); });   // remote: a game of RomM that is not here yet
			return found == files.cend() ? nullptr : *found; }));

	FileData* found = nullptr;
	for (auto& search : searches)
	{
		FileData* file = search.get();
		if (found == nullptr)
			found = file;
	}
	return found;
}

static FileData* findFile(const NetPlayGame& game, const std::string& core)
{
	std::vector<SystemData*> systems;
	for (auto system : SystemData::sSystemVector)
		if (es_netplay_searchable_system(system->isNetplaySupported(), false, false))
			systems.push_back(system);

	if (!game.crc.empty())
	{
		FileData* file = find(systems, [&game](FileData* file)
		    { return file->getMetadata(MetaDataId::Crc32) == game.crc; });
		if (file != nullptr)
			return file;
	}

	std::string wanted;
	es_netplay_game_name(view(game.name), &wanted, Utils::RustText::append);
	std::erase_if(systems, [&core](SystemData* system)
	    { return !es_netplay_searchable_system(system->isNetplaySupported(), true, hasCore(system, core)); });
	FileData* file = find(systems, [&wanted](FileData* file)
	    {
		const std::string name = file->getName();
		const std::string stem = Utils::FileSystem::getStem(file->getPath());
		return es_netplay_is_game(view(name), view(stem), view(wanted)); });
	if (file != nullptr)
		file->checkCrc32();
	return file;
}

NetPlayGame::NetPlayGame(const EsLobbyGame& game, bool isLan)
    : name(text(game.name)), user(text(game.user)), country(text(game.country)), frontend(text(game.frontend)), core(text(game.core)),
      version(text(game.version)), crc(text(game.crc)), ip(text(game.ip)), session(text(game.session)), port(game.port),
      hasPassword(game.hasPassword), hasWatchPassword(game.hasWatchPassword), file(nullptr), found{ isLan, false, false, false }
{
	const std::string coreName = netPlayCore(core);
	file = findFile(*this, coreName);
	if (file == nullptr)
		return;

	const std::string fileCrc = crc.empty() ? "" : file->getMetadata(MetaDataId::Crc32);
	const bool fileHasCore = !core.empty() && hasCore(file->getSourceFileData()->getSystem(), coreName);
	found = es_netplay_found(isLan, true, view(crc), view(fileCrc), view(core), fileHasCore);
}
