// Gamelist routes of the web server: a partial gamelist.xml adds or removes games, reloading the
// system when it is not loaded yet and updating every collection that holds the removed games.
#include "services/HttpServerThreadInternal.h"

#include "FileData.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "guis/GuiMenu.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"

#define base64_encode httpServerThreadGamelist_base64_encode
#include "httplib.h"
#undef base64_encode

#include <string>
#include <unordered_map>
#include <vector>

void registerGamelistRoutes(httplib::Server* server, Window* window)
{
	server->Post(R"(/addgames/(/?.*))", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		if (req.body.empty())
		{
			res.set_content("400 bad request - body is missing", "text/html");
			res.status = 400;
			return;
		}

		std::string systemName = req.matches[1];

		bool deleteSystem = false;

		SystemData* system = SystemData::getSystem(systemName);		
		if (system == nullptr)
		{
			system = SystemData::loadSystem(systemName, false);
			if (system == nullptr)
			{
				res.set_content("404 System not found", "text/html");
				res.status = 404;
				return;
			}

			deleteSystem = true;
		}

		Utils::FileSystem::FileSystemCache::reset();
			
		std::unordered_map<std::string, FileData*> fileMap;
		fileMap[system->getRootFolder()->getPath()] = system->getRootFolder();
		for (auto file : system->getRootFolder()->getFilesRecursive(GAME | FOLDER))
			fileMap[file->getPath()] = file;

		auto fileList = loadGamelistFile(req.body, system, fileMap, SIZE_MAX, false);
		if (fileList.size() == 0)
		{
			res.set_content("204 No game added / updated", "text/html");
			res.status = 204;

			if (deleteSystem)
				delete system;

			return;
		}
	
		for (auto file : fileList)
			file->getMetadata().setDirty();

		for (auto file : system->getRootFolder()->getFilesRecursive(GAME))
			if (fileMap.find(file->getPath()) != fileMap.cend())
				file->getMetadata().setDirty();

		updateGamelist(system);

		if (deleteSystem)
		{		
			delete system;

			res.set_content("201 Game added. System not updated", "text/html");
			res.status = 201;

			Window* w = window;
			window->postToUiThread([w]() { GuiMenu::updateGameLists(w, false); });
		}
		else if (ViewController::hasInstance())
		{
			window->postToUiThread([system]()
			{
				ViewController::get()->onFileChanged(system->getRootFolder(), FILE_METADATA_CHANGED); // Update root folder			
			});
		}

		res.set_content("OK", "text/html"); });

	server->Post(R"(/removegames/(/?.*))", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		if (req.body.empty())
		{
			res.set_content("400 bad request - body is missing", "text/html");
			res.status = 400;
			return;
		}

		auto systemName = req.matches[1];

		SystemData* system = SystemData::getSystem(systemName);
		if (system == nullptr)
		{
			res.set_content("404 not found", "text/html");
			res.status = 404;
			return;
		}

		std::unordered_map<std::string, FileData*> fileMap;
		fileMap[system->getRootFolder()->getPath()] = system->getRootFolder();
		for (auto file : system->getRootFolder()->getFilesRecursive(GAME | FOLDER))
			fileMap[file->getPath()] = file;

		auto fileList = loadGamelistFile(req.body, system, fileMap, SIZE_MAX, false);
		if (fileList.size() == 0)
		{
			res.set_content("204 No game removed", "text/html");
			res.status = 204;
			return;
		}

		std::vector<SystemData*> systems;
		systems.push_back(system);

		for (auto file : fileList)
		{
			removeFromGamelistRecovery(file);

			auto filePath = file->getPath();
			if (Utils::FileSystem::exists(filePath))
				Utils::FileSystem::removeFile(filePath);

			for (auto sys : SystemData::sSystemVector)
			{
				if (!sys->isCollection())
					continue;

				auto copy = sys->getRootFolder()->FindByPath(filePath);
				if (copy != nullptr)
				{
					sys->getRootFolder()->removeFromVirtualFolders(file);
					systems.push_back(sys);
				}
			}

			system->getRootFolder()->removeFromVirtualFolders(file);
			// delete file; intentionnal mem leak
		}

		if (ViewController::hasInstance())
		{
			window->postToUiThread([systems]()
			{
				for (auto changedSystem : systems)
					ViewController::get()->onFileChanged(changedSystem->getRootFolder(), FILE_REMOVED); // Update root folder			
			});
		}
		
		res.set_content("OK", "text/html"); });
}
