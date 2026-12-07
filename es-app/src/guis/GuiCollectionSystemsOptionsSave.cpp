// Save and close step of the collections page: the two collection lists are written back to their
// settings, then the finalizer reloads the systems or the whole view depending on what changed.
#include "guis/GuiCollectionSystemsOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "components/OptionListComponent.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

#include <string>

void GuiCollectionSystemsOptions::addSaveHandlers()
{
	addSaveFunc([this]
	    {
		std::string newAutoSettings = Utils::String::vectorToCommaString(autoOptionList->getSelectedObjects());
		std::string newCustomSettings = Utils::String::vectorToCommaString(customOptionList->getSelectedObjects());

		bool dirty = Settings::getInstance()->setString("CollectionSystemsAuto", newAutoSettings);
		dirty |= Settings::getInstance()->setString("CollectionSystemsCustom", newCustomSettings);

		if (dirty)
			setVariable("reloadAll", true); });

	onFinalize([this]
	    {
		if (getVariable("reloadSystems"))
		{
			Window* window = mWindow;
			window->renderSplashScreen(_("Loading..."));

			ViewController::get()->goToStart();
			delete ViewController::get();
			ViewController::init(window);
			CollectionSystemManager::deinit();
			CollectionSystemManager::init(window);
			SystemData::loadConfig(window);

			GuiComponent* gui;
			while ((gui = window->peekGui()) != nullptr) 
			{
				window->removeGui(gui);
				if (gui != this)
					delete gui;
			}
			ViewController::get()->reloadAll(nullptr, false); // Avoid reloading themes a second time
			window->closeSplashScreen();

			window->pushGui(ViewController::get());
		}
		else if (getVariable("reloadAll"))
		{			
			Settings::getInstance()->saveFile();

			CollectionSystemManager::get()->loadEnabledListFromSettings();
			CollectionSystemManager::get()->updateSystemsList();
			ViewController::get()->goToStart();
			ViewController::get()->reloadAll(mWindow);
			mWindow->closeSplashScreen();
		} });
}
