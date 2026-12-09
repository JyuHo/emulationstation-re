#include "HttpServerThread.h"
#include "HttpServerThreadInternal.h"
#include "httplib.h"
#include "Log.h"


#include "utils/Platform.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "FileData.h"
#include "views/ViewController.h"
#include <unordered_map>
#include "CollectionSystemManager.h"
#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "utils/FileSystemUtil.h"
#include "HttpApi.h"
#include "HttpFileApi.h"
#include "Settings.h"
#include "ApiSystem.h"

#include "ThreadedHasher.h"
#include "scrapers/ThreadedScraper.h"
#include "ContentInstaller.h"
#include "InputManager.h"

/*

Misc APIS
-----------------
GET  /caps                                                      -> capability info
GET  /restart
GET  /quit
GET  /emukill
GET  /reloadgames
POST /messagebox												-> body must contain the message text as text/plain
POST /notify													-> body must contain the message text as text/plain
POST /launch													-> body must contain the exact file path as text/plain
POST /input														-> body must contain an input name (left, right, up, down, a, b...) as text/plain
GET  /runningGame
GET  /runningGame/achievements                                  -> RetroAchievements progress of the running game
GET  /isIdle

System/Games APIS
-----------------
GET  /systems
GET  /systems/{systemName}
GET  /systems/{systemName}/logo
GET  /systems/{systemName}/games/{gameId}
POST /systems/{systemName}/games/{gameId}						-> body must contain the game metadata to save as application/json
GET  /systems/{systemName}/games/{gameId}/media/{mediaType}
POST /systems/{systemName}/games/{gameId}/media/{mediaType}		-> body must contain the file bytes to save. Content-type must be valid.

Store APIs
----------
POST /addgames/{systemName}										-> body must contain partial gamelist.xml file as application/xml
POST /removegames/{systemName}									-> body must contains partial gamelist.xml file as application/xml

File manager APIs (see HttpFileApi.h)
-----------------
GET    /files/roots
GET    /files/list?root={id}&path={relative}
GET    /files/download?root={id}&path={relative}
PUT    /files/upload?root={id}&path={relative}[&overwrite=1]		-> body must contain the file bytes
PUT    /files/mkdir?root={id}&path={relative}
PUT    /files/rename?root={id}&path={relative}&to={relative}
DELETE /files?root={id}&path={relative}[&recursive=1]

File APIs
---------
GET /resources/{path relative to resources}"					-> any file in resources
GET /{path relative to resources/services}"						-> any other file in resources/services

*/
HttpServerThread::HttpServerThread(Window* window) : mWindow(window)
{
	LOG(LogDebug) << "HttpServerThread : Starting";

	mHttpServer = nullptr;

	// creer le thread
	mFirstRun = true;
	mRunning = true;
	mThread = new std::thread(&HttpServerThread::run, this);
}

HttpServerThread::~HttpServerThread()
{
	LOG(LogDebug) << "HttpServerThread : Exit";

	if (mHttpServer != nullptr)
	{
		mHttpServer->stop();
		delete mHttpServer;
		mHttpServer = nullptr;
	}

	mRunning = false;
	mThread->join();
	delete mThread;
}

static std::map<std::string, std::string> mimeTypes = 
{
	{ "txt", "text/plain" },
	{ "html", "text/html" },
	{ "htm", "text/html" },
	{ "css", "text/css" },
	{ "jpeg", "image/jpg" },
	{ "jpg", "image/jpg" },
	{ "png", "image/png" },
	{ "gif", "image/gif" },
	{ "webp", "image/webp" },
	{ "svg", "image/svg+xml" },
	{ "ico", "image/x-icon" },
	{ "json", "application/json" },
	{ "pdf", "application/pdf" },
	{ "js", "application/javascript" },
	{ "wasm", "application/wasm" },
	{ "xml", "application/xml" },
	{ "xhtml", "application/xhtml+xml" }
};

std::string HttpServerThread::getMimeType(const std::string &path)
{
	auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(path));
	if (ext[0] == '.')
		ext = ext.substr(1);

	auto it = mimeTypes.find(ext);
	if (it != mimeTypes.cend())
		return it->second;
	
	return "text/plain";
}

bool isAllowed(const httplib::Request& req, httplib::Response& res)
{
	if (req.remote_addr != "127.0.0.1" && !Settings::getInstance()->getBool("PublicWebAccess"))
	{
		LOG(LogWarning) << "HttpServerThread : Access disabled for " + req.remote_addr;

		res.set_content("403 - Forbidden", "text/html");
		res.status = 403;
		return false;
	}

	return true;
}

// The route groups are registered in the order the server has always used: the home page, the file
// manager, the system and game APIs, the actions and the gamelist import, then the static resources
// and the catch-all that serves the services directory. The catch-all must stay last.
void HttpServerThread::run()
{
	mHttpServer = new httplib::Server();

	mHttpServer->new_task_queue = []
	{
		return new httplib::ThreadPool(2, CPPHTTPLIB_THREAD_POOL_COUNT);
	};

	registerHomeRoutes(mHttpServer);
	HttpFileApi::registerRoutes(mHttpServer, isAllowed);
	registerSystemRoutes(mHttpServer, mWindow);
	registerGameRoutes(mHttpServer, mWindow);
	registerActionRoutes(mHttpServer, mWindow);
	registerGamelistRoutes(mHttpServer, mWindow);
	registerResourceRoutes(mHttpServer);

	try
	{
		std::string ip = "127.0.0.1";

		if (Settings::getInstance()->getBool("PublicWebAccess"))
			ip = "0.0.0.0";

		mHttpServer->listen(ip.c_str(), 1234);
	}
	catch (...)
	{

	}
}
