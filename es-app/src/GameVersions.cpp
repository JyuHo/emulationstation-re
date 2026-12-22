// Parent / clone groups in the gamelists and menus. Adapted from batocera-emulationstation 874d7925a.
#include "GameVersions.h"
#include "FileData.h"
#include "LangParser.h"
#include "LocaleES.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/StringUtil.h"
#include "views/gamelist/GameNameFormatter.h"
#include <algorithm>
#include <unordered_map>

void GameVersions::invalidate()
{
	FolderData::invalidateParentChildIndex();
}

// The version a listing shows for a group, or nullptr when the group stays hidden there
static FileData* shownVersion(FileData* parent, const std::vector<FileData*>& listed, bool isCollection)
{
	auto isListed = [&listed](FileData* version)
	{ return std::find(listed.cbegin(), listed.cend(), version) != listed.cend(); };

	FileData* defaultVersion = parent->getDefaultVersion()->getSourceFileData();

	// In a game system, versions listed away from their parent (another folder) stay hidden: the parent's folder shows the group
	if (isListed(defaultVersion) && (isCollection || isListed(parent)))
		return defaultVersion;
	if (isListed(parent))
		return parent;

	return isCollection ? listed.front() : nullptr;
}

std::unordered_set<FileData*> GameVersions::hiddenVersions(const std::vector<FileData*>& items, bool isCollection)
{
	std::unordered_set<FileData*> hidden;
	if (!Settings::getInstance()->getBool("GroupCloneGames"))
		return hidden;

	// Groups are resolved on the games' own systems, so that collections group them too
	std::vector<FileData*> parents;
	std::unordered_map<FileData*, std::vector<FileData*>> listedVersions;
	for (auto item : items)
	{
		FileData* source = item->getType() == GAME ? item->getSourceFileData() : nullptr;
		FileData* parent = source != nullptr ? source->getVersionGroupParent() : nullptr;
		if (parent == nullptr || (parent == source && source->getChildGames().empty()))
			continue;

		auto& listed = listedVersions[parent];
		if (listed.empty())
			parents.push_back(parent);
		listed.push_back(source);
	}

	for (auto parent : parents)
	{
		const auto& listed = listedVersions[parent];
		FileData* shown = shownVersion(parent, listed, isCollection);
		for (auto version : listed)
			if (version != shown)
				hidden.insert(version);
	}

	return hidden;
}

bool GameVersions::isEntryOf(FileData* cursor, FileData* game)
{
	if (cursor->getSourceFileData() == game->getSourceFileData())
		return true;

	return cursor->hasVersions() && cursor->getVersionGroupParent() == game->getVersionGroupParent();
}

std::vector<FileData*> GameVersions::versionsOf(FileData* game)
{
	FileData* parent = game->getVersionGroupParent();

	std::vector<FileData*> versions = { parent };
	for (auto child : parent->getChildGames())
		versions.push_back(child);

	auto it = std::find(versions.begin(), versions.end(), parent->getDefaultVersion()->getSourceFileData());
	if (it != versions.end())
		std::rotate(versions.begin(), it, it + 1);

	return versions;
}

std::set<std::string> GameVersions::parentExtensions(FileData* game)
{
	return game != nullptr ? game->getSourceFileData()->getSystem()->getExtensions() : std::set<std::string>();
}

std::string GameVersions::label(FileData* version)
{
	std::string name = version->getMetadata().getName();
	return name.empty() ? version->getDisplayName() : name;
}

std::string GameVersions::badges(FileData* version)
{
	std::vector<std::string> badges;
	if (version->getFavorite())
		badges.push_back(_U("\uF006"));

	version->detectLanguageAndRegion(false);
	std::string flag = getLangFlag(LangInfo::getFlag(version->getMetadata(MetaDataId::Language), version->getMetadata(MetaDataId::Region)));
	if (!flag.empty())
		badges.push_back(flag);

	SystemData* system = version->getSourceFileData()->getSystem();
	if (SaveStateRepository::isEnabled(version) && system->getSaveStateRepository()->hasSaveStates(version))
		badges.push_back(_U("\uF0C7"));

	if (version->hasCheevos())
		badges.push_back(_U("\uF091"));

	return Utils::String::join(badges, "  ");
}
