// System routes of the web server: quit and restart, the capability and system lists, the running
// game and idle state, the system logo and one system as JSON. The quit menu runs on the UI thread.
#include "services/HttpServerThreadInternal.h"

#include "ApiSystem.h"
#include "ContentInstaller.h"
#include "FileData.h"
#include "HttpApi.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThreadedHasher.h"
#include "guis/GuiMenu.h"
#include "scrapers/ThreadedScraper.h"
#include "utils/Platform.h"

#define base64_encode httpServerThreadSystem_base64_encode
#include "httplib.h"
#undef base64_encode

#include <string>

void registerSystemRoutes(httplib::Server* server, Window* window)
{
	server->Get("/quit", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;


		// http://127.0.0.1/quit?confirm=menu
		if (req.has_param("confirm") && req.get_param_value("confirm") == "menu")
		{
			// the HTTP thread must not build GUI components
			window->postToUiThread([window]()
			    { GuiMenu::openQuitMenu_static(window); });
			return;
		}

		Utils::Platform::quitES(); });

	server->Get("/restart", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		Utils::Platform::quitES(Utils::Platform::QuitMode::REBOOT); });

	server->Get("/emukill", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		ApiSystem::getInstance()->emuKill(); });

	server->Get("/caps", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		res.set_content(HttpApi::getCaps(), "application/json"); });

	server->Get("/systems", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		res.set_content(HttpApi::getSystemList(), "application/json"); });

	server->Get("/runningGame", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		std::string ret = HttpApi::getRunnningGameInfo();
		if (ret.empty())
		{
			res.set_content("{\"msg\":\"NO GAME RUNNING\"}", "application/json");
			res.status = 201;
		}
		else
			res.set_content(ret, "application/json"); });

	// Achievements of the running game, unlocked first ({} when it has none to show)
	server->Get("/runningGame/achievements", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		res.set_content(HttpApi::getRunningGameAchievements(), "application/json"); });

	server->Get("/isIdle", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		bool idle = 
			HttpApi::getRunnningGameInfo().empty() && 
			!ThreadedScraper::isRunning() && 
			!ContentInstaller::isRunning() &&
			!ThreadedHasher::isRunning();

		if (idle)
		{
			res.set_content("[ true ]", "application/json");
			res.status = 200;
		}
		else
		{
			res.set_content("[ false ]", "application/json");
			res.status = 201;
		} });

	server->Get(R"(/systems/(/?.*)/logo)", [](const httplib::Request& req, httplib::Response& res)
	    {		
		if (!isAllowed(req, res))
			return;

		std::string systemName = req.matches[1];
		SystemData* system = SystemData::getSystem(systemName);
		if (system != nullptr)
		{
			auto theme = system->getTheme();
			if (theme != nullptr)
			{
				const ThemeData::ThemeElement* elem = theme->getElement("system", "logo", "image");
				if (elem && elem->has("path"))
				{
					std::string logo = elem->get<std::string>("path");
					auto data = ResourceManager::getInstance()->getFileData(logo);
					if (data.ptr)
					{
						res.set_content((char*)data.ptr.get(), data.length, HttpServerThread::getMimeType(logo).c_str());
						return;
					}
				}
			}
		}

		res.set_content("404 not found", "text/html");
		res.status = 404; });
}
