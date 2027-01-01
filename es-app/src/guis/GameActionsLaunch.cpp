// The ways to launch the game, and to find another one.
#include "guis/GameActions.h"

#include "ApiSystem.h"
#include "FileFilterIndex.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "components/SwitchComponent.h"
#include "es_rust_ui_layout.h"
#include "es_rust_ui_more.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiSaveState.h"
#include "guis/GuiSettings.h"
#include "utils/RustText.h"
#include "views/ViewController.h"

void GameActions::openSaveStates(Window* window, FileData* game)
{
	window->pushGui(new GuiSaveState(window, game, [game](SaveState* state)
	    {
		LaunchGameOptions options;
		options.saveStateInfo = state;
		ViewController::get()->launch(game, options); }));
}

void GameActions::launchGame(Window* window, FileData* game)
{
	ViewController::get()->launch(game);
}

void GameActions::openNetplay(Window* window, FileData* game)
{
	GuiSettings* msgBox = new GuiSettings(window, _("NETPLAY"));
	msgBox->setSubTitle(game->getName());
	msgBox->addGroup(_("START GAME"));
	msgBox->addEntry(_U("\uF144 ") + _("HOST A NETPLAY GAME"), false, [window, msgBox, game]
	    {
		if (!es_network_connected(Utils::RustText::view(ApiSystem::getInstance()->getIpAddress())))
		{
			window->pushGui(new GuiMsgBox(window, _("YOU ARE NOT CONNECTED TO A NETWORK"), _("OK"), nullptr));
			return;
		}
		LaunchGameOptions options;
		options.netPlayMode = SERVER;
		ViewController::get()->launch(game, options);
		msgBox->close(); });
	msgBox->addGroup(_("OPTIONS"));
	// public announce
	auto public_announce = std::make_shared<SwitchComponent>(window);
	public_announce->setState(SystemConf::getInstance()->getBool("global.netplay_public_announce"));
	msgBox->addWithLabel(_("PUBLICLY ANNOUNCE GAME"), public_announce);
	msgBox->addSaveFunc([public_announce]
	    { SystemConf::getInstance()->setBool("global.netplay_public_announce", public_announce->getState()); });

	// passwords
	msgBox->addInputTextConfigRow(_("PLAYER PASSWORD"), "global.netplay.password", false);
	msgBox->addInputTextConfigRow(_("VIEWER PASSWORD"), "global.netplay.spectatepassword", false);
	window->pushGui(msgBox);
}

// The games whose name looks like the one of this game
void GameActions::findSimilarGames(Window* window, FileData* game)
{
	auto all = SystemData::getSystem("all");
	auto index = all->getIndex(true);

	FileFilterIndex* copyOfIndex = new FileFilterIndex();
	copyOfIndex->copyFrom(index);

	index->resetFilters();
	index->setTextFilter(game->getName(), true);

	// Create As Popup And Set Exit Function
	// We need to restore index when we are finished as we are using all games collection
	ViewController::get()->getGameListView(all, true, [index, copyOfIndex]()
	    {
		index->copyFrom((FileFilterIndex*)copyOfIndex);
		delete copyOfIndex; });
}
