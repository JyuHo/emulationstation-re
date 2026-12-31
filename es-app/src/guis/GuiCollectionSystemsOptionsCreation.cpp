// The new collections: an editable one is a list of games, and a dynamic one is a filter.
#include "guis/GuiCollectionSystemsOptions.h"

#include "CollectionSystemManager.h"
#include "es_rust_collections_page.h"
#include "es_rust_ui_finish.h"
#include "FileFilterIndex.h"
#include "GuiGamelistFilter.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

namespace
{
	// Adds a collection to the ones that are shown
	void showCollection(const std::string& name)
	{
		std::string shown;
		es_collections_appended(Utils::RustText::view(Settings::getInstance()->getString("CollectionSystemsCustom")), Utils::RustText::view(name), &shown, Utils::RustText::append);
		Settings::getInstance()->setString("CollectionSystemsCustom", shown);
		Settings::getInstance()->saveFile();
		CollectionSystemManager::get()->loadEnabledListFromSettings();
		CollectionSystemManager::get()->updateSystemsList();
	}

	void closePages(Window* window)
	{
		while (window->peekGui() != nullptr && window->peekGui() != ViewController::get())
			delete window->peekGui();
	}

	void openCollection(Window* window, SystemData* collection, const std::string& name)
	{
		window->renderSplashScreen();
		CollectionSystemManager::get()->reloadCollection(name, false);
		ViewController::get()->goToGameList(collection, true);
		window->closeSplashScreen();
	}

	// They close the pages, the one that asked for it too
	void createEditable(Window* window, const std::string& name)
	{
		SystemData* collection = CollectionSystemManager::get()->addNewCustomCollection(name);
		showCollection(name);
		ViewController::get()->reloadAll();
		ViewController::get()->goToStart();
		ViewController::get()->goToSystemView(collection);
		CollectionSystemManager::get()->saveCustomCollection(collection);   // its file exists even without games

		closePages(window);
		openCollection(window, collection, name);
	}

	// It searches for its name. If the user typed it, the page of the filter follows instead
	void createDynamic(Window* window, const std::string& name, bool isTyped)
	{
		CollectionFilter filter;
		if (!isTyped)
			filter.setTextFilter(Utils::String::toUpper(name));
		filter.create(name);

		SystemData* collection = CollectionSystemManager::get()->addNewCustomCollection(name);
		showCollection(name);
		ViewController::get()->reloadAll(nullptr, false);
		ViewController::get()->goToStart();

		closePages(window);

		const auto collections = CollectionSystemManager::get()->getCustomCollectionSystems();
		const auto it = collections.find(name);
		if (!isTyped || it == collections.cend() || it->second.filteredIndex == nullptr)
		{
			openCollection(window, collection, name);
			return;
		}

		auto* page = new GuiGamelistFilter(window, it->second.filteredIndex);
		page->onFinalize([window, collection, name]
		    { openCollection(window, collection, name); });
		window->pushGui(page);
	}
}   // namespace

void GuiCollectionSystemsOptions::addCollectionCreation()
{
	addGroup(_("CREATE CUSTOM COLLECTION"));
	for (const bool isDynamic : { false, true })
	{
		const std::string title = isDynamic ? _("CREATE NEW DYNAMIC COLLECTION") : _("CREATE NEW EDITABLE COLLECTION");
		addEntry(title, true, [this, title, isDynamic]
		    { openCreation(title, isDynamic); });
	}
}

// The name is typed, or it is the one of a collection that the theme knows
void GuiCollectionSystemsOptions::openCreation(const std::string& title, bool isDynamic)
{
	const auto ask = [this, isDynamic]
	{
		const auto onName = [this, isDynamic](const std::string& name)
		{ create(name, isDynamic, true); };
		const EsTextEditorKind editor = es_text_editor_kind(false, false, Settings::getInstance()->getBool("UseOSK"));
		if (editor == EsTextEditorKind::OnScreenKeyboard)
			mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("New Collection Name"), "", onName, false));
		else
			mWindow->pushGui(new GuiTextEditPopup(mWindow, _("New Collection Name"), "", onName, false));
	};

	const auto themed = CollectionSystemManager::get()->getUnusedSystemsFromTheme();
	if (themed.empty())
	{
		ask();
		return;
	}

	auto* page = new GuiSettings(mWindow, title);
	page->addGroup(_("CREATE CUSTOM COLLECTION"));
	page->addEntry(_("ENTER NAME"), true, ask);
	page->addGroup(_("CREATE FROM THEME"));
	for (const std::string& name : themed)
		page->addEntry(Utils::String::toUpper(name), false, [this, name, isDynamic]
		    { create(name, isDynamic, false); });
	mWindow->pushGui(page);
}

// It closes the pages: the row that asks for it must end its work before
void GuiCollectionSystemsOptions::create(const std::string& name, bool isDynamic, bool isTyped)
{
	mWindow->postToUiThread([this, name, isDynamic, isTyped]
	    {
		saveCollections();
		const std::string freeName = CollectionSystemManager::get()->getValidNewCollectionName(name);
		if (isDynamic)
			createDynamic(mWindow, freeName, isTyped);
		else
			createEditable(mWindow, freeName); }, this);
}
