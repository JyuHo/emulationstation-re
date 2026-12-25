// Parent / clone groups: the versions of a game (regions, revisions, hacks, MAME clones) behind one gamelist entry.
// Adapted from batocera-emulationstation 874d7925a.
#include "FileData.h"
#include "MameNames.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include <atomic>
#include <mutex>
#include <unordered_map>

using Utils::RustText::view;

struct ParentChildIndex
{
	unsigned int version = 0;
	std::unordered_map<const FileData*, FileData*> parentOf;
	std::unordered_map<const FileData*, std::vector<FileData*>> childrenOf;
};

// Bumped by every change that can alter the groups: an index built with an older value is rebuilt on next use
static std::atomic<unsigned int> sIndexVersion(1);
static std::mutex sIndexLock;

static bool groupingEnabled()
{
	return Settings::getInstance()->getBool("GroupCloneGames");
}

static FolderData* rootOf(const FileData* game)
{
	SystemData* system = game->getSystem();
	return system != nullptr ? system->getRootFolder() : nullptr;
}

FileData* FileData::getParentGame() const
{
	FolderData* root = groupingEnabled() ? rootOf(this) : nullptr;
	return root != nullptr ? root->findParentGame(this) : nullptr;
}

std::vector<FileData*> FileData::getChildGames() const
{
	FolderData* root = groupingEnabled() ? rootOf(this) : nullptr;
	return root != nullptr ? root->findChildGames(this) : std::vector<FileData*>();
}

FileData* FileData::getMediaParentGame() const
{
	if (getType() != GAME)
		return nullptr;

	return const_cast<FileData*>(this)->getSourceFileData()->getParentGame();
}

FileData* FileData::getVersionGroupParent()
{
	FileData* source = getSourceFileData();
	FileData* parent = source->getParentGame();
	return parent != nullptr ? parent : source;
}

// Default version of the group of this parent: nullptr when the parent has no other version
static FileData* findGroupDefaultVersion(FileData* parent)
{
	auto children = parent->getChildGames();
	if (children.empty())
		return nullptr;

	std::string path = parent->getMetadata().get(MetaDataId::DefaultVersion);
	for (auto child : children)
		if (!path.empty() && child->getPath() == path)
			return child;

	return parent;
}

bool FileData::hasVersions()
{
	if (getType() != GAME)
		return false;

	FileData* source = getSourceFileData();
	FileData* parent = getVersionGroupParent();
	FileData* defaultVersion = findGroupDefaultVersion(parent);

	// The parent, or the version shown in its place
	return defaultVersion != nullptr && (source == parent || source == defaultVersion);
}

FileData* FileData::getDefaultVersion()
{
	FileData* defaultVersion = hasVersions() ? findGroupDefaultVersion(getVersionGroupParent()) : nullptr;
	if (defaultVersion == nullptr || defaultVersion == getSourceFileData())
		return this;

	return defaultVersion;
}

void FileData::setDefaultVersion(FileData* version)
{
	FileData* parent = getVersionGroupParent();
	FileData* source = version != nullptr ? version->getSourceFileData() : nullptr;

	std::string value = source == nullptr || source == parent ? "" : source->getPath();
	if (parent->getMetadata().get(MetaDataId::DefaultVersion) != value)
		parent->setMetadata(MetaDataId::DefaultVersion, value);
}

bool FileData::askVersionAtLaunch()
{
	SystemData* system = getSourceFileData()->getSystem();
	return system != nullptr && system->getBoolSetting("ShowVersionSelectorOnLaunch");
}

void FolderData::invalidateParentChildIndex()
{
	sIndexVersion++;
}

// What Rust needs to find the parent of a game. The texts are kept until then
struct VersionTexts
{
	explicit VersionTexts(const FileData& game)
	    : path(game.getPath()), parent(game.getMetadata(MetaDataId::ParentGame))
	{
		// Arcade systems: the parent of a MAME clone is the cloneof set of arcaderoms.xml
		SystemData* system = game.getSystem();
		if (!parent.empty() || system == nullptr || !(system->hasPlatformId(PlatformIds::ARCADE) || system->hasPlatformId(PlatformIds::NEOGEO)))
			return;

		cloneOf = MameNames::getInstance()->getCloneOf(Utils::FileSystem::getStem(path));
		const SystemEnvironmentData* data = cloneOf.empty() ? nullptr : game.getSystemEnvData();
		if (data == nullptr)
		{
			cloneOf.clear();
			return;
		}

		folder = data->mStartPath;
		for (const std::string& extension : data->mSearchExtensions)
			extensions.push_back(view(extension));
	}

	EsVersion version() const
	{
		return { view(path), view(parent), view(cloneOf), view(folder), { extensions.data(), extensions.size() } };
	}

	std::string path;
	std::string parent;
	std::string cloneOf;
	std::string folder;
	std::vector<EsText> extensions;   // those of the system
};

// One pass over the games, in rust/es-utils/src/game_versions.rs. The caller holds sIndexLock.
ParentChildIndex* FolderData::getParentChildIndex()
{
	if (mParentChildIndex == nullptr)
		mParentChildIndex = std::make_shared<ParentChildIndex>();

	ParentChildIndex* index = mParentChildIndex.get();
	unsigned int version = sIndexVersion;
	if (index->version == version)
		return index;

	std::vector<FileData*> games = getFilesRecursive(GAME);

	std::vector<VersionTexts> texts;
	texts.reserve(games.size());
	for (const FileData* game : games)
		texts.emplace_back(*game);

	std::vector<EsVersion> versions;
	versions.reserve(games.size());
	for (const VersionTexts& game : texts)
		versions.push_back(game.version());

	std::vector<int64_t> places(games.size());
	es_versions_parents({ versions.data(), versions.size() }, places.data());

	index->parentOf.clear();
	index->childrenOf.clear();

	for (size_t i = 0; i < games.size(); i++)
	{
		if (places[i] < 0)
			continue;

		FileData* parent = games[places[i]];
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
