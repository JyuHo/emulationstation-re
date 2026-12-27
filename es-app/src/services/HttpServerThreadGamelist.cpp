// Gamelist pages of the web server: a partial gamelist.xml adds or removes games, reloading the
// system when it is not loaded yet and updating every collection that holds the removed games.
#include "services/HttpServerThreadInternal.h"

#include "FileData.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiMenu.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"

#include <memory>
#include <unordered_map>
#include <vector>

namespace
{
	using Files = std::unordered_map<std::string, FileData*>;

	Files allFiles(SystemData* system)
	{
		Files files;
		files[system->getRootFolder()->getPath()] = system->getRootFolder();
		for (auto file : system->getRootFolder()->getFilesRecursive(GAME | FOLDER))
			files[file->getPath()] = file;
		return files;
	}

	void addGames(const WebRequest& request, WebAnswer& answer, Window* window)
	{
		std::unique_ptr<SystemData> loaded;   // a system without any game yet: only for the time of its gamelist
		SystemData* system = SystemData::getSystem(request.system);
		if (system == nullptr)
		{
			loaded.reset(SystemData::loadSystem(request.system, false));
			system = loaded.get();
			if (system == nullptr)
			{
				answer.html(404, "404 System not found");
				return;
			}
		}

		Utils::FileSystem::FileSystemCache::reset();

		Files files = allFiles(system);
		const auto added = loadGamelistFile(request.body, system, files, SIZE_MAX, false);
		if (added.empty())
		{
			answer.html(204, "");
			return;
		}

		for (auto file : added)
			file->getMetadata().setDirty();

		for (auto file : system->getRootFolder()->getFilesRecursive(GAME))
			if (files.contains(file->getPath()))
				file->getMetadata().setDirty();

		updateGamelist(system);

		if (loaded != nullptr)
		{
			loaded.reset();
			window->postToUiThread([window]()
			    { GuiMenu::updateGameLists(window, false); });
			answer.html(201, "OK");
			return;
		}

		if (ViewController::hasInstance())
			window->postToUiThread([system]()
			    { ViewController::get()->onFileChanged(system->getRootFolder(), FILE_METADATA_CHANGED); });
		answer.html(200, "OK");
	}

	// Removes a game from its system and deletes its file. The collections that had it are added to `changed`.
	void removeGame(FileData* file, SystemData* system, std::vector<SystemData*>& changed)
	{
		removeFromGamelistRecovery(file);

		const auto path = file->getPath();
		if (Utils::FileSystem::exists(path))
			Utils::FileSystem::removeFile(path);

		for (auto collection : SystemData::sSystemVector)
		{
			if (!collection->isCollection() || collection->getRootFolder()->FindByPath(path) == nullptr)
				continue;

			collection->getRootFolder()->removeFromVirtualFolders(file);
			changed.push_back(collection);
		}

		system->getRootFolder()->removeFromVirtualFolders(file);
		// delete file; intentionnal mem leak
	}

	void removeGames(const WebRequest& request, WebAnswer& answer, Window* window)
	{
		SystemData* system = SystemData::getSystem(request.system);
		if (system == nullptr)
		{
			answer.html(404, "404 not found");
			return;
		}

		Files files = allFiles(system);
		const auto removed = loadGamelistFile(request.body, system, files, SIZE_MAX, false);
		if (removed.empty())
		{
			answer.html(204, "");
			return;
		}

		std::vector<SystemData*> changed = { system };
		for (auto file : removed)
			removeGame(file, system, changed);

		if (ViewController::hasInstance())
			window->postToUiThread([changed]()
			    {
				for (auto changedSystem : changed)
					ViewController::get()->onFileChanged(changedSystem->getRootFolder(), FILE_REMOVED); });
		answer.html(200, "OK");
	}
}   // namespace

bool answerGamelistPage(const WebRequest& request, WebAnswer& answer, Window* window)
{
	if (request.page == EsWebPage::AddGames)
		addGames(request, answer, window);
	else if (request.page == EsWebPage::RemoveGames)
		removeGames(request, answer, window);
	else
		return false;

	return true;
}
