// Parent / clone groups: the versions of a game (regions, revisions, hacks, MAME clones) behind one gamelist entry. Rust
// finds them: rust/es-utils/src/game_version_rules.rs
#include "FileData.h"
#include "GameTree.h"
#include "LibraryHost.h"

namespace
{
	FileData* versionOf(const FileData* game, EsGameVersion what)
	{
		const EsLibraryHost host = libraryHost();
		return es_game_version(&host, game->getNode(), what);
	}
}   // namespace

FileData* FileData::getParentGame() const
{
	return versionOf(this, ES_VERSION_PARENT);
}

std::vector<FileData*> FileData::getChildGames() const
{
	std::vector<FileData*> children;
	const EsLibraryHost host = libraryHost();
	es_game_versions(&host, getNode(), ES_VERSIONS_CHILDREN, &children, GameTree::setFiles);
	return children;
}

FileData* FileData::getMediaParentGame() const
{
	return versionOf(this, ES_VERSION_MEDIA_PARENT);
}

FileData* FileData::getVersionGroupParent()
{
	return versionOf(this, ES_VERSION_GROUP_PARENT);
}

bool FileData::hasVersions()
{
	const EsLibraryHost host = libraryHost();
	return es_game_has_versions(&host, getNode());
}

FileData* FileData::getDefaultVersion()
{
	return versionOf(this, ES_VERSION_DEFAULT);
}

void FileData::setDefaultVersion(FileData* version)
{
	const EsLibraryHost host = libraryHost();
	es_game_choose_version(&host, getNode(), version != nullptr ? &version->getNode() : nullptr);
}

bool FileData::askVersionAtLaunch()
{
	const EsLibraryHost host = libraryHost();
	return es_game_asks_version(&host, getNode());
}
