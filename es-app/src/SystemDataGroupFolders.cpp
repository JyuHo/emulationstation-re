// The folders of the system groups.
//
// A group has a folder for each of its systems, that shows the games of this system. The folder
// has the logo of the system in the theme, and a description with its first games.
#include "SystemDataGroups.h"

#include "es_rust_system_groups.h"
#include "utils/RustText.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Settings.h"
#include "ThemeData.h"

#include <algorithm>
#include <memory>

namespace
{
	// The description of the folder of a system in its group
	std::string describe(SystemData* system)
	{
		const std::vector<FileData*> games = system->getRootFolder()->getFilesRecursive(GAME, true);
		const size_t shown = std::min<size_t>(games.size(), 2);
		std::vector<std::string> gameTexts;
		gameTexts.reserve(shown);
		for (size_t i = 0; i < shown; i++)
			gameTexts.push_back(games[i]->getName());
		std::vector<EsText> names;
		names.reserve(shown);
		for (const std::string& gameText : gameTexts)
			names.push_back(Utils::RustText::view(gameText));

		std::string gameNames;
		es_system_folder_names({ names.data(), names.size() }, &gameNames, Utils::RustText::append);

		const int count = system->getGameCountInfo()->totalGames;
		char text[1024];
		snprintf(text, sizeof(text), ngettext("This collection contains %i game: %s", "This collection contains %i games, including: %s", count), count, gameNames.c_str());
		return text;
	}

	// A folder of the group, that shows the games of one of its systems
	void addChildSystem(FolderData* root, SystemData* system)
	{
		const std::vector<FileData*> games = system->getRootFolder()->getChildren();
		if (games.empty())
			return;

		auto* folder = new FolderData(system->getRootFolder()->getPath(), system, false);
		folder->setMetadata(system->getRootFolder()->getMetadata());
		if (folder->getMetadata(MetaDataId::Desc).empty())
			folder->setMetadata(MetaDataId::Desc, describe(system));
		root->addChild(folder);

		if (folder->getMetadata(MetaDataId::Image).empty() && system->getTheme())
		{
			const ThemeData::ThemeElement* logo = system->getTheme()->getElement("system", "logo", "image");
			if (logo && logo->has("path"))
			{
				const std::string path = logo->get<std::string>("path");
				folder->setMetadata(MetaDataId::Image, path);
				folder->setMetadata(MetaDataId::Thumbnail, path);
				folder->enableVirtualFolderDisplay(true);
			}
		}

		for (FileData* game : games)
			folder->addChild(game, false);
		folder->getMetadata().resetChangedFlag();
	}
}   // namespace

// A group that is not one of the systems. es_systems.cfg can describe it all the same, or else it is like its first system
SystemData* SystemData::createGroup(const std::string& name, const SystemData* firstChild)
{
	SystemMetadata metadata;
	const std::unique_ptr<SystemData> source(loadSystem(name, false));
	if (source != nullptr)
		metadata = source->getSystemMetadata();
	else
	{
		metadata = firstChild->getSystemMetadata();
		metadata.fullName = name;
		metadata.themeFolder = name;
	}
	metadata.name = name;

	auto* group = new SystemData(metadata, new SystemEnvironmentData, nullptr, false, true);
	group->mIsGameSystem = false;
	return group;
}

void SystemData::createGroupedSystems()
{
	const SystemGroups found = SystemGroups::find();
	for (const SystemData* system : found.parents)
		system->mEnvData->mGroup = "";
	for (const SystemData* system : found.alone)
		system->mEnvData->mAutoUngroup = true;

	for (const SystemGroup& item : found.groups)
	{
		const bool isNew = item.system == nullptr;
		SystemData* group = isNew ? createGroup(item.name, item.children.front()) : item.system;
		group->mIsGroupSystem = true;

		if (item.isHidden)
		{
			group->mHidden = true;
			if (isNew)
				sSystemVector.push_back(group);
			for (const SystemData* child : item.children)
				child->mEnvData->mGroup = "";
			continue;
		}

		FolderData* root = group->getRootFolder();
		for (SystemData* child : item.children)
			addChildSystem(root, child);

		if (isNew && root->getChildCount() > 0)
		{
			group->loadTheme();

			auto defaultView = Settings::getInstance()->getString(group->getName() + ".defaultView");
			auto gridSizeOverride = Vector2f::parseString(Settings::getInstance()->getString(group->getName() + ".gridSize"));
			group->setSystemViewMode(defaultView, gridSizeOverride, false);

			sSystemVector.push_back(group);
		}

		root->getMetadata().resetChangedFlag();
	}
}
