// Parent / clone groups in the gamelists and menus. Adapted from batocera-emulationstation 874d7925a.
#include "GameVersions.h"
#include "FileData.h"
#include "GameTree.h"
#include "LibraryHost.h"
#include "utils/RustText.h"

void GameVersions::invalidate()
{
	es_library_forget_versions();
}

std::unordered_set<FileData*> GameVersions::hiddenVersions(const std::vector<FileData*>& items, bool isCollection)
{
	std::vector<EsTreeId> nodes;
	nodes.reserve(items.size());
	for (const FileData* item : items)
		nodes.push_back(item->getNode());

	std::vector<FileData*> hidden;
	const EsLibraryHost host = libraryHost();
	es_game_hidden_versions(&host, { nodes.data(), nodes.size() }, isCollection, &hidden, GameTree::setFiles);
	return { hidden.cbegin(), hidden.cend() };
}

bool GameVersions::isEntryOf(FileData* cursor, FileData* game)
{
	const EsLibraryHost host = libraryHost();
	return es_game_is_entry_of(&host, cursor->getNode(), game->getNode());
}

std::vector<FileData*> GameVersions::versionsOf(FileData* game)
{
	std::vector<FileData*> versions;
	const EsLibraryHost host = libraryHost();
	es_game_versions(&host, game->getNode(), ES_VERSIONS_GROUP, &versions, GameTree::setFiles);
	return versions;
}

std::set<std::string> GameVersions::parentExtensions(FileData* game)
{
	if (game == nullptr)
		return {};
	std::vector<std::string> extensions;
	const EsLibraryHost host = libraryHost();
	es_game_parent_extensions(&host, game->getNode(), &extensions, Utils::RustText::addItem);
	return { extensions.cbegin(), extensions.cend() };
}

std::string GameVersions::label(FileData* version)
{
	std::string label;
	const EsLibraryHost host = libraryHost();
	es_game_text(&host, version->getNode(), ES_GAME_VERSION_LABEL, &label, Utils::RustText::append);
	return label;
}

std::string GameVersions::badges(FileData* version)
{
	std::string badges;
	const EsLibraryHost host = libraryHost();
	es_game_text(&host, version->getNode(), ES_GAME_VERSION_BADGES, &badges, Utils::RustText::append);
	return badges;
}
