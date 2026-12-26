#include <SystemData.h>
#include "guis/GuiCollectionSystemsOptions.h"

#include "components/OptionListComponent.h"
#include "components/SwitchComponent.h"
#include "guis/GuiSettings.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/GuiTextEditPopup.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"
#include "CollectionSystemManager.h"
#include "Window.h"
#include "GuiMenu.h"
#include "ApiSystem.h"
#include "GuiGamelistFilter.h"
#include "views/gamelist/IGameListView.h"
// Game collection settings: the page itself only assembles the steps below, which each own a file,
// and applies the settings update that the creation of a collection needs.
GuiCollectionSystemsOptions::GuiCollectionSystemsOptions(Window* window) 
	: GuiSettings(window, _("GAME COLLECTION SETTINGS").c_str())
{
	initializeMenu();
}
void GuiCollectionSystemsOptions::initializeMenu()
{
	addGroup(_("COLLECTIONS TO DISPLAY"));
	addSystemsDisplayed();
	addSystemsToMenu();
	addGroupedSystems();
	addCollectionCreation();
	addPart(EsSettingsPart::Collections, { .open = [this](EsRowAction)
	                                         { addStartSystem(); } });
	addSaveHandlers();
}

GuiCollectionSystemsOptions::~GuiCollectionSystemsOptions()
{
}
void GuiCollectionSystemsOptions::updateSettings(const std::string& newAutoSettings, const std::string& newCustomSettings)
{
	bool dirty = Settings::getInstance()->setString("CollectionSystemsAuto", newAutoSettings);
	dirty |= Settings::getInstance()->setString("CollectionSystemsCustom", newCustomSettings);

	if (dirty)
	{
		Settings::getInstance()->saveFile();
		CollectionSystemManager::get()->loadEnabledListFromSettings();
		CollectionSystemManager::get()->updateSystemsList();		
		ViewController::get()->reloadAll();
		ViewController::get()->goToStart();
	}
}
