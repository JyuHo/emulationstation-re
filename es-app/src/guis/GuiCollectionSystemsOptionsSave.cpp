// What the page of the collections writes when it closes, and what is read again then.
#include "guis/GuiCollectionSystemsOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/CollectionsPageLists.h"
#include "views/ViewController.h"

void GuiCollectionSystemsOptions::saveCollections()
{
	const bool isAutomaticChanged = CollectionsPage::save("CollectionSystemsAuto", ',', mAutomaticNames, mAutomatic->getSelectedObjects());
	const bool isCustomChanged = CollectionsPage::save("CollectionSystemsCustom", ',', mCustomNames, mCustom->getSelectedObjects());
	if (isAutomaticChanged || isCustomChanged)
		setVariable("reloadAll", true);
}

// What must be read again once the page has written its settings
void GuiCollectionSystemsOptions::reload()
{
	Window* window = mWindow;
	if (getVariable("reloadSystems"))
	{
		window->renderSplashScreen(_("Loading..."));

		ViewController::get()->goToStart();
		delete ViewController::get();
		ViewController::init(window);
		CollectionSystemManager::deinit();
		CollectionSystemManager::init(window);
		SystemData::loadConfig(window);

		while (GuiComponent* gui = window->peekGui())
		{
			window->removeGui(gui);
			if (gui != this)   // it deletes itself after this
				delete gui;
		}
		ViewController::get()->reloadAll(nullptr, false);   // the themes were just read
		window->closeSplashScreen();
		window->pushGui(ViewController::get());
	}
	else if (getVariable("reloadAll"))
	{
		Settings::getInstance()->saveFile();
		CollectionSystemManager::get()->loadEnabledListFromSettings();
		CollectionSystemManager::get()->updateSystemsList();
		ViewController::get()->goToStart();
		ViewController::get()->reloadAll(window);
		window->closeSplashScreen();
	}
}
