// Action pages of the web server: reload the gamelists, show a message or a notification, forward
// a storage event, launch a game and inject an input. Everything that touches the UI is posted to
// the UI thread, since the server runs on its own thread.
#include "services/HttpServerThreadInternal.h"

#include "FileData.h"
#include "InputManager.h"
#include "Scripting.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

namespace
{
	FileData* findGame(const std::string& name)
	{
		const auto path = Utils::FileSystem::getAbsolutePath(name);
		for (auto system : SystemData::sSystemVector)
		{
			// a group's parent (ports, megadrive) is a real system with games of its own; synthetic
			// groups are not game systems
			if (system->isCollection() || !system->isGameSystem())
				continue;

			for (auto file : system->getRootFolder()->getFilesRecursive(GAME))
				if (file->getFullPath() == path || file->getPath() == path)
					return file;
		}

		return nullptr;
	}

	void launch(FileData* game, Window* window)
	{
		window->postToUiThread([window, game]()
		    {
			window->cancelScreenSaver();
			// The game was not selected in the UI, so hooks that follow the selection
			// (marquees, backglass, DMD) would otherwise keep showing the previous game.
			Scripting::fireEvent("game-selected", game->getSourceFileData()->getSystem()->getName(), game->getPath(), game->getName());
			ViewController::get()->launch(game); });
	}

	// Presses then releases a button of the keyboard. False if there is no such button.
	bool press(const std::string& name, Window* window)
	{
		InputConfig* config = InputManager::getInstance()->getInputConfigByDevice(DEVICE_KEYBOARD);
		Input input;
		if (config == nullptr || !config->getInputByName(name, &input))
			return false;

		window->postToUiThread([window, config, input]()
		    {
			Input event = input;
			window->input(config, event);
			event.value = 0;
			window->input(config, event); });
		return true;
	}
}   // namespace

bool answerActionPage(const WebRequest& request, WebAnswer& answer, Window* window)
{
	const std::string& body = request.body;
	switch (request.page)
	{
	case EsWebPage::ReloadGames:
		window->postToUiThread([window]()
		    { GuiMenu::updateGameLists(window, false); });
		return true;

	case EsWebPage::MessageBox:
		window->postToUiThread([body, window]()
		    { window->pushGui(new GuiMsgBox(window, body)); });
		return true;

	case EsWebPage::Notify:
		window->displayNotificationMessage(body);
		return true;

	case EsWebPage::StorageEvent:
		window->postToUiThread([window, body]()
		    { window->processStorageRequest(body); });
		answer.text(200, "OK");
		return true;

	case EsWebPage::Launch:
	{
		FileData* game = findGame(body);
		if (game != nullptr)
			launch(game, window);
		return true;
	}

	case EsWebPage::Input:
		if (press(Utils::String::trim(body), window))
			answer.text(200, "OK");
		else
			answer.text(400, "400 bad request - unknown input");
		return true;

	default:
		return false;
	}
}
