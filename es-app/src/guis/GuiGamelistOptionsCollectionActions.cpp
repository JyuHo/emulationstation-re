#include "guis/GuiGamelistOptions.h"

#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "es_rust_collections_page.h"
#include "Settings.h"
#include "guis/GuiGamelistFilter.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"
#include "Window.h"

// Edit the saved filter of the current dynamic collection.
void GuiGamelistOptions::editCollectionFilters()
{
	std::map<std::string, CollectionSystemData> customCollections = CollectionSystemManager::get()->getCustomCollectionSystems();
	auto customCollection = customCollections.find(getCustomCollectionName());
	if (customCollection == customCollections.cend())
		return;

	if (customCollection->second.filteredIndex == nullptr)
		return;

	mFiltersChanged = true;
	GuiGamelistFilter* ggf = new GuiGamelistFilter(mWindow, customCollection->second.filteredIndex);
	mWindow->pushGui(ggf);
}

// Ask for a name, then create a dynamic collection from the current text filter.
void GuiGamelistOptions::createNewCollectionFilter()
{
	std::string defName = Utils::String::toLower(mSystem->getIndex(false)->getTextFilter());

	if (Settings::getInstance()->getBool("UseOSK"))
		mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("New Collection Name"), defName, [this](const std::string& val)
		    { createCollection(val); }, false));
	else
		mWindow->pushGui(new GuiTextEditPopup(mWindow, _("New Collection Name"), defName, [this](const std::string& val)
		    { createCollection(val); }, false));
}

// Persist the new collection, reload the collection systems and open it.
void GuiGamelistOptions::createCollection(const std::string& inName)
{
	std::string name = CollectionSystemManager::get()->getValidNewCollectionName(inName);

	std::string setting;
	es_collections_appended(Utils::RustText::view(Settings::getInstance()->getString("CollectionSystemsCustom")), Utils::RustText::view(name), &setting, Utils::RustText::append);
	Settings::getInstance()->setString("CollectionSystemsCustom", setting);

	CollectionFilter cf;
	cf.createFromSystem(name, mSystem);
	cf.save();

	SystemData* newSys = CollectionSystemManager::get()->addNewCustomCollection(name);

	mFiltersChanged = false;

	Window* window = mWindow;

	window->renderSplashScreen();

	GuiComponent* topGui = window->peekGui();
	window->removeGui(topGui);

	while (window->peekGui() && window->peekGui() != ViewController::get())
		delete window->peekGui();

	CollectionSystemManager::get()->loadEnabledListFromSettings();
	CollectionSystemManager::get()->updateSystemsList();
	ViewController::get()->goToStart();
	ViewController::get()->reloadAll();

	ViewController::get()->goToSystemView(newSys);

	window->closeSplashScreen();
}
