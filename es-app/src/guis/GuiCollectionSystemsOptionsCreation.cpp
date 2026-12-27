// Creation of new collections from the collections page: an empty collection, a dynamic one with a
// text filter, or one of the folders the current theme provides. Creation reloads the system lists.
#include "guis/GuiCollectionSystemsOptions.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "GuiGamelistFilter.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "components/OptionListComponent.h"
#include "guis/GuiSettings.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

#include <map>
#include <string>

void GuiCollectionSystemsOptions::addCollectionCreation()
{
	addGroup(_("CREATE CUSTOM COLLECTION"));

	auto unusedFolders = CollectionSystemManager::get()->getUnusedSystemsFromTheme();

	auto createCustomCollection = [this, unusedFolders](const std::string& label, bool dynamicCollection)
	{
		auto window = mWindow;

		auto finalCreateCollection = [this, dynamicCollection, window](const std::string& newVal)
		{
			window->postToUiThread([this, newVal, dynamicCollection]()
			    {
				if (dynamicCollection)
					createFilterCollection(newVal, true);
				else
					createCollection(newVal); });
		};

		if (unusedFolders.size() == 0)
		{
			if (Settings::getInstance()->getBool("UseOSK"))
				mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("New Collection Name"), "", finalCreateCollection, false));
			else
				mWindow->pushGui(new GuiTextEditPopup(mWindow, _("New Collection Name"), "", finalCreateCollection, false));

			return;
		}

		auto s = new GuiSettings(mWindow, label);

		s->addGroup(_("CREATE CUSTOM COLLECTION"));
		s->addEntry(_("ENTER NAME"), true, [window, finalCreateCollection]
		    {
				if (Settings::getInstance()->getBool("UseOSK"))
					window->pushGui(new GuiTextEditPopupKeyboard(window, _("New Collection Name"), "", finalCreateCollection, false));
				else
					window->pushGui(new GuiTextEditPopup(window, _("New Collection Name"), "", finalCreateCollection, false)); });

		s->addGroup(_("CREATE FROM THEME"));

		// add Custom Systems
		for (auto it = unusedFolders.cbegin(); it != unusedFolders.cend(); it++)
		{
			const std::string& name = *it;
			s->addEntry(Utils::String::toUpper(name), false, [name, this, dynamicCollection]
			    {
				// It deletes this page: the row must end its work before
				mWindow->postToUiThread([name, this, dynamicCollection]
				    {
					if (dynamicCollection)
						createFilterCollection(name, false);
					else
						createCollection(name); }); });
		}

		mWindow->pushGui(s);
	};

	addEntry(_("CREATE NEW EDITABLE COLLECTION").c_str(), true, [createCustomCollection]
	    { createCustomCollection(_("CREATE NEW EDITABLE COLLECTION"), false); });
	addEntry(_("CREATE NEW DYNAMIC COLLECTION").c_str(), true, [createCustomCollection]
	    { createCustomCollection(_("CREATE NEW DYNAMIC COLLECTION"), true); });
}

// An editable collection is a list of games saved by the user: the manager reserves a unique name,
// the collection becomes the current view, and the page closes so the game list is visible.
void GuiCollectionSystemsOptions::createCollection(const std::string& inName)
{
	std::string name = CollectionSystemManager::get()->getValidNewCollectionName(inName);
	SystemData* newSys = CollectionSystemManager::get()->addNewCustomCollection(name);
	customOptionList->add(name, name, true);

	std::string outCustom = Utils::String::vectorToCommaString(customOptionList->getSelectedObjects());
	updateSettings(outCustom);

	ViewController::get()->goToSystemView(newSys);

	// Make sure the physical file is created
	CollectionSystemManager::get()->saveCustomCollection(newSys);

	Window* window = mWindow;
	while (window->peekGui() && window->peekGui() != ViewController::get())
		delete window->peekGui();

	window->renderSplashScreen();

	CollectionSystemManager::get()->reloadCollection(name, false);
	ViewController::get()->goToGameList(newSys, true);

	window->closeSplashScreen();
}

// A dynamic collection keeps a filter instead of a game list. When editFilters is false the text
// filter is the upper-cased name; when it is true the filter page opens on the new collection.
void GuiCollectionSystemsOptions::createFilterCollection(const std::string& inName, bool editFilters)
{
	std::string name = CollectionSystemManager::get()->getValidNewCollectionName(inName);
	if (name.empty())
		return;

	CollectionFilter cf;

	if (!editFilters)
		cf.setTextFilter(Utils::String::toUpper(name));

	cf.create(name);

	SystemData* newSys = CollectionSystemManager::get()->addNewCustomCollection(name);

	std::string setting = Settings::getInstance()->getString("CollectionSystemsCustom");
	setting = setting.empty() ? name : setting + "," + name;
	if (Settings::getInstance()->setString("CollectionSystemsCustom", setting))
		Settings::getInstance()->saveFile();

	CollectionSystemManager::get()->loadEnabledListFromSettings();
	CollectionSystemManager::get()->updateSystemsList();
	ViewController::get()->reloadAll(nullptr, false);
	ViewController::get()->goToStart();

	std::map<std::string, CollectionSystemData> customCollections = CollectionSystemManager::get()->getCustomCollectionSystems();
	auto customCollection = customCollections.find(name);
	if (customCollection == customCollections.cend())
		return;

	Window* window = mWindow;

	GuiComponent* topGui = window->peekGui();
	if (topGui != nullptr)
		window->removeGui(topGui);

	while (window->peekGui() && window->peekGui() != ViewController::get())
		delete window->peekGui();

	if (!editFilters)
	{
		CollectionSystemManager::get()->reloadCollection(name, false);
		ViewController::get()->goToGameList(newSys, true);
		return;
	}

	GuiGamelistFilter* ggf = new GuiGamelistFilter(window, customCollection->second.filteredIndex);

	ggf->onFinalize([name, newSys, window]()
	    {
		window->renderSplashScreen();

		CollectionSystemManager::get()->reloadCollection(name, false);						
		ViewController::get()->goToGameList(newSys, true);

		window->closeSplashScreen(); });

	window->pushGui(ggf);
}
