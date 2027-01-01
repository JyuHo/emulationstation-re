// Parent / clone groups: the versions of a game (regions, revisions, hacks, MAME clones) behind one gamelist entry.
// Adapted from batocera-emulationstation 874d7925a.
#include "FileData.h"
#include "es_rust_game_version_rules.h"
#include "utils/RustText.h"
#include <atomic>
#include <mutex>

const EsGameVersionRulesHost& gameVersionRulesHost();

struct ParentChildIndex
{
	unsigned int version = 0;
	std::unordered_map<const FileData*, FileData*> parentOf;
	std::unordered_map<const FileData*, std::vector<FileData*>> childrenOf;
};

// Bumped by every change that can alter the groups: an index built with an older value is rebuilt on next use
static std::atomic<unsigned int> sIndexVersion(1);
static std::mutex sIndexLock;

FileData* FileData::getParentGame() const
{
	return static_cast<FileData*>(es_file_parent_game(&gameVersionRulesHost(), const_cast<FileData*>(this)));
}

std::vector<FileData*> FileData::getChildGames() const
{
	std::vector<FileData*> children;
	const auto add = [](void* out, void* node) noexcept
	{ static_cast<std::vector<FileData*>*>(out)->push_back(static_cast<FileData*>(node)); };
	es_file_child_games(&gameVersionRulesHost(), const_cast<FileData*>(this), &children, add);
	return children;
}

FileData* FileData::getMediaParentGame() const
{
	return static_cast<FileData*>(es_file_media_parent(&gameVersionRulesHost(), const_cast<FileData*>(this)));
}

FileData* FileData::getVersionGroupParent()
{
	return static_cast<FileData*>(es_file_version_group_parent(&gameVersionRulesHost(), this));
}

bool FileData::hasVersions()
{
	return es_file_has_versions(&gameVersionRulesHost(), this);
}

FileData* FileData::getDefaultVersion()
{
	return static_cast<FileData*>(es_file_default_version(&gameVersionRulesHost(), this));
}

void FileData::setDefaultVersion(FileData* version)
{
	es_file_set_default_version(&gameVersionRulesHost(), this, version);
}

bool FileData::askVersionAtLaunch()
{
	return es_file_ask_version_at_launch(&gameVersionRulesHost(), this);
}

void FolderData::invalidateParentChildIndex()
{
	sIndexVersion++;
}

// One pass over the games, in rust/es-utils/src/game_version_rules.rs and game_versions.rs. The caller holds sIndexLock.
ParentChildIndex* FolderData::getParentChildIndex()
{
	if (mParentChildIndex == nullptr)
		mParentChildIndex = std::make_shared<ParentChildIndex>();

	ParentChildIndex* index = mParentChildIndex.get();
	unsigned int version = sIndexVersion;
	if (index->version == version)
		return index;

	std::vector<FileData*> games = getFilesRecursive(GAME);
	std::vector<const void*> handles;
	handles.reserve(games.size());
	for (const FileData* game : games)
		handles.push_back(game);

	std::vector<int64_t> places(games.size());
	es_file_versions_parents(&gameVersionRulesHost(), handles.data(), handles.size(), places.data());

	index->parentOf.clear();
	index->childrenOf.clear();

	for (size_t i = 0; i < games.size(); i++)
	{
		if (places[i] < 0 || static_cast<size_t>(places[i]) >= games.size())
			continue;

		FileData* parent = games[static_cast<size_t>(places[i])];
		index->parentOf[games[i]] = parent;
		index->childrenOf[parent].push_back(games[i]);
	}

	index->version = version;
	return index;
}

FileData* FolderData::findParentGame(const FileData* game)
{
	std::unique_lock<std::mutex> lock(sIndexLock);

	auto index = getParentChildIndex();
	auto it = index->parentOf.find(game);
	return it != index->parentOf.cend() ? it->second : nullptr;
}

std::vector<FileData*> FolderData::findChildGames(const FileData* game)
{
	std::unique_lock<std::mutex> lock(sIndexLock);

	auto index = getParentChildIndex();
	auto it = index->childrenOf.find(game);
	return it != index->childrenOf.cend() ? it->second : std::vector<FileData*>();
}
