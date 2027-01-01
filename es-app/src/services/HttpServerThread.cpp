#include "HttpServerThread.h"
#include "HttpServerThreadInternal.h"

#include "FileData.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust_web_games.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <exception>

using Utils::RustText::text;
using Utils::RustText::view;

/*

Misc APIS
-----------------
GET  /caps                                                      -> capability info
GET  /restart
GET  /quit                                                      -> with ?confirm=menu, shows the menu
GET  /emukill
GET  /reloadgames
POST /messagebox                                                -> body must contain the message text as text/plain
POST /notify                                                    -> body must contain the message text as text/plain
POST /launch                                                    -> body must contain the exact file path as text/plain
POST /input                                                     -> body must contain an input name (left, right, up, down, a, b...) as text/plain
GET  /runningGame
GET  /runningGame/achievements                                  -> RetroAchievements progress of the running game
GET  /isIdle

System/Games APIS
-----------------
GET  /systems
GET  /systems/{systemName}
GET  /systems/{systemName}/logo
GET  /systems/{systemName}/games
GET  /systems/{systemName}/games/{gameId}
POST /systems/{systemName}/games/{gameId}                       -> body must contain the game metadata to save as application/json
GET  /systems/{systemName}/games/{gameId}/media/{mediaType}
POST /systems/{systemName}/games/{gameId}/media/{mediaType}     -> body must contain the file bytes to save. Content-type must be valid.

Store APIs
----------
POST /addgames/{systemName}                                     -> body must contain partial gamelist.xml file as application/xml
POST /removegames/{systemName}                                  -> body must contains partial gamelist.xml file as application/xml

File manager APIs
-----------------
GET    /files/roots                                             -> the folders that the API can reach, as JSON
GET    /files/list?root={id}&path={relative}                    -> content of a folder, as JSON
GET    /files/download?root={id}&path={relative}                -> file bytes (add &inline=1 to display it instead of saving it)
PUT    /files/upload?root={id}&path={relative}                  -> body = file bytes. Add &overwrite=1 to replace an existing file
PUT    /files/mkdir?root={id}&path={relative}                   -> creates a folder
PUT    /files/rename?root={id}&path={relative}&to={relative}    -> moves a file or folder inside the same root
DELETE /files?root={id}&path={relative}                         -> deletes a file, or a folder with &recursive=1

Every path is relative to its root and is refused if it leaves it ("..", or a symbolic link pointing outside). From the
network (public web access), the file manager needs the password set in the menu, sent as HTTP Basic auth, and stays
closed while no password is set. From this computer, it only checks that the Host header is local, so a web page opened
in a browser cannot reach it through DNS rebinding.

File APIs
---------
GET /resources/{path relative to resources}                     -> any file in resources
GET /{path relative to resources/services}                      -> any other file in resources/services

*/
namespace
{
	const uint16_t PORT = 1234;

	bool isPublic(void* /*context*/)
	{
		return Settings::getInstance()->getBool("PublicWebAccess");
	}

	void password(void* /*context*/, void* out, EsAppend append)
	{
		const std::string password = Settings::getInstance()->getString("WebAccessPassword");
		append(out, reinterpret_cast<const uint8_t*>(password.data()), password.size());
	}

	void folders(void* /*context*/, EsWebFolders* folders)
	{
		for (auto system : SystemData::sSystemVector)
		{
			const FolderData* root = system->getRootFolder();
			if (!es_web_is_folder_system(system->isCollection(), system->isGroupSystem(), system->isGameSystem(), root != nullptr))
				continue;

			const std::string path = root->getPath();
			es_web_add_folder(folders, view(""), view(system->getName()), view(path));
		}

		auto add = [folders](const char* id, const char* name, const std::string& path)
		{ es_web_add_folder(folders, view(id), view(name), view(path)); };
		add("bios", "BIOS", Paths::getBiosPath());
		add("saves", "Saves", Paths::getSavesPath());
		add("screenshots", "Screenshots", Paths::getScreenShotPath());
		add("config", "Configuration", Paths::getConfigPath());
	}

	bool resource(void* /*context*/, EsText path, void* out, EsAppend append)
	{
		try
		{
			const std::string name = ResourceManager::getInstance()->getResourcePath(text(path));
			if (Utils::FileSystem::isDirectory(name))
				return false;

			const auto file = ResourceManager::getInstance()->getFileData(name);
			if (file.ptr)
				append(out, file.ptr.get(), file.length);
			return file.ptr != nullptr;
		}
		catch (const std::exception& error)   // no exception can go through Rust
		{
			LOG(LogError) << "Web server: " << error.what();
			return false;
		}
	}

	void answer(void* context, EsWebPage page, const EsWebAsked* asked, EsWebAnswer* out)
	{
		const WebRequest request = { page, text(asked->system), text(asked->game), text(asked->media), text(asked->body), text(asked->contentType), asked->wantsPaths };
		WebAnswer answer(out);
		auto window = static_cast<Window*>(context);
		try
		{
			answerSystemPage(request, answer, window) || answerGamePage(request, answer, window) || answerActionPage(request, answer, window) ||
			    answerGamelistPage(request, answer, window);
		}
		catch (const std::exception& error)
		{
			LOG(LogError) << "Web server: " << error.what();
			answer.html(500, "500 error");
		}
	}

	void log(void* /*context*/, bool isWarning, EsText message)
	{
		LOG(isWarning ? LogWarning : LogInfo) << "Web server: " << text(message);
	}
}   // namespace

HttpServerThread::HttpServerThread(Window* window)
{
	const EsWebHost host = { window, isPublic, password, folders, resource, answer, log };
	mServer.reset(es_web_start(isPublic(nullptr), PORT, &host));
	if (mServer == nullptr)
	{
		LOG(LogWarning) << "Web server: the port " << PORT << " is not free";
	}
}

void HttpServerThread::Stop::operator()(EsWebServer* server) const
{
	es_web_stop(server);
}
