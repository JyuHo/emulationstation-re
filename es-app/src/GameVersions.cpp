// Parent / clone groups in the gamelists and menus. Adapted from batocera-emulationstation 874d7925a.
#include "GameVersions.h"
#include "FileData.h"
#include "es_rust_game_version_rules.h"
#include "utils/RustText.h"

const EsGameVersionRulesHost& gameVersionRulesHost();

void GameVersions::invalidate()
{
	FolderData::invalidateParentChildIndex();
}

std::unordered_set<FileData*> GameVersions::hiddenVersions(const std::vector<FileData*>& items, bool isCollection)
{
	std::unordered_set<FileData*> hidden;
	std::vector<const void*> handles;
	handles.reserve(items.size());
	for (FileData* item : items)
		handles.push_back(item);

	const auto add = [](void* out, void* node) noexcept
	{ static_cast<std::unordered_set<FileData*>*>(out)->insert(static_cast<FileData*>(node)); };
	es_game_hidden_versions(&gameVersionRulesHost(), handles.data(), handles.size(), isCollection, &hidden, add);
	return hidden;
}

bool GameVersions::isEntryOf(FileData* cursor, FileData* game)
{
	return es_game_version_is_entry_of(&gameVersionRulesHost(), cursor, game);
}

std::vector<FileData*> GameVersions::versionsOf(FileData* game)
{
	std::vector<FileData*> versions;
	const auto add = [](void* out, void* node) noexcept
	{ static_cast<std::vector<FileData*>*>(out)->push_back(static_cast<FileData*>(node)); };
	es_game_versions_of(&gameVersionRulesHost(), game, &versions, add);
	return versions;
}

std::set<std::string> GameVersions::parentExtensions(FileData* game)
{
	std::set<std::string> extensions;
	const auto add = [](void* out, EsText extension) noexcept
	{ static_cast<std::set<std::string>*>(out)->insert(Utils::RustText::text(extension)); };
	es_game_version_parent_extensions(&gameVersionRulesHost(), game, &extensions, add);
	return extensions;
}

std::string GameVersions::label(FileData* version)
{
	std::string name;
	es_game_version_label(&gameVersionRulesHost(), version, &name, Utils::RustText::append);
	return name;
}

std::string GameVersions::badges(FileData* version)
{
	std::string badges;
	es_game_version_badges(&gameVersionRulesHost(), version, &badges, Utils::RustText::append);
	return badges;
}
