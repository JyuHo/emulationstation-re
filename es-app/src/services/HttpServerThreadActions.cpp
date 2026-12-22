// Action routes of the web server: reload the gamelists, show a message or a notification, forward
// a storage event, launch a game and inject an input. Everything that touches the UI is posted to
// the UI thread, since the server runs on its own thread.
#include "services/HttpServerThreadInternal.h"

#include "FileData.h"
#include "Gamelist.h"
#include "InputManager.h"
#include "Log.h"
#include "Scripting.h"
#include "SystemData.h"
#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"

#define base64_encode httpServerThreadActions_base64_encode
#include "httplib.h"
#undef base64_encode

#include <string>

void registerActionRoutes(httplib::Server* server, Window* window)
{
	server->Get("/reloadgames", [window](const httplib::Request& req, httplib::Response& res)
	    {	
		if (!isAllowed(req, res))
			return;

		Window* w = window;
		window->postToUiThread([w]()
		{
			GuiMenu::updateGameLists(w, false);
		}); });

	server->Post("/messagebox", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		if (req.body.empty())
		{
			res.set_content("400 bad request - body is missing", "text/html");
			res.status = 400;
			return;
		}

		auto msg = req.body;
		Window* w = window;
		window->postToUiThread([msg, w]() { w->pushGui(new GuiMsgBox(w, msg)); }); });

	server->Post("/notify", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		if (req.body.empty())
		{
			res.set_content("400 bad request - body is missing", "text/html");
			res.status = 400;
			return;
		}

		window->displayNotificationMessage(req.body); });

	server->Post("/storage/event", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		if (req.body.empty())
		{
			res.set_content("400 bad request - body is missing", "text/plain");
			res.status = 400;
			return;
		}

		std::string eventLine = req.body;
		Window* w = window;
		
		window->postToUiThread([w, eventLine]() { 
            w->processStorageRequest(eventLine); 
        });

        res.set_content("OK", "text/plain"); });

	server->Post("/launch", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		if (req.body.empty())
		{
			res.set_content("400 bad request - body is missing", "text/html");
			res.status = 400;
			return;
		}

		auto path = Utils::FileSystem::getAbsolutePath(req.body);

		for (auto system : SystemData::sSystemVector)
		{
			// a group's parent (ports, megadrive) is a real system with games of its own; synthetic
			// groups are not game systems
			if (system->isCollection() || !system->isGameSystem())
				continue;

			for (auto file : system->getRootFolder()->getFilesRecursive(GAME))
			{
				if (file->getFullPath() == path || file->getPath() == path)
				{
					Window* w = window;
					window->postToUiThread([w, file]() {
						w->cancelScreenSaver();
						// The game was not selected in the UI, so hooks that follow the selection
						// (marquees, backglass, DMD) would otherwise keep showing the previous game.
						Scripting::fireEvent("game-selected", file->getSourceFileData()->getSystem()->getName(), file->getPath(), file->getName());
						ViewController::get()->launch(file);
					});
					return;
				}
			}
		} });

	server->Post("/input", [window](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		InputConfig* config = InputManager::getInstance()->getInputConfigByDevice(DEVICE_KEYBOARD);

		Input input;
		if (config == nullptr || !config->getInputByName(Utils::String::trim(req.body), &input))
		{
			res.set_content("400 bad request - unknown input", "text/plain");
			res.status = 400;
			return;
		}

		Window* w = window;
		window->postToUiThread([w, config, input]()
		{
			Input event = input;
			w->input(config, event);
			event.value = 0;
			w->input(config, event);
		});

		res.set_content("OK", "text/plain"); });
}
