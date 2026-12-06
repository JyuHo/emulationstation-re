#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "FileFilterIndex.h"
#include "LocaleES.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "views/UIModeController.h"
#include "components/SwitchComponent.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommDownload.h"
#include "guis/GuiSaveState.h"
#include "guis/GuiSettings.h"
#include "views/ViewController.h"

void GuiGameOptions::setupGameSection(bool isImageViewer)
{
	FileData* game = mGame;

	if (game->getType() != GAME)
		return;

	mMenu.addGroup(_("GAME"));

	if (SaveStateRepository::isEnabled(game))
	{
		mMenu.addEntry(_("SAVESTATES"), false, [this, game]
		    {
			mWindow->pushGui(new GuiSaveState(mWindow, game, [game](SaveState* state)
			{
				LaunchGameOptions options;
				options.saveStateInfo = state;
				ViewController::get()->launch(game, options);
			}));

			close(); });
	}
	else
	{
		mMenu.addEntry(isImageViewer ? _("OPEN") : _("LAUNCH"), false, [this, game]
		    {
			ViewController::get()->launch(game);
			close(); });
	}

	if (game->isNetplaySupported())
	{
		mMenu.addEntry(_("START A NETPLAY GAME"), false, [this, game]
		    {
			GuiSettings* msgBox = new GuiSettings(mWindow, _("NETPLAY"));
			msgBox->setSubTitle(game->getName());
			msgBox->addGroup(_("START GAME"));
			msgBox->addEntry(_U("\uF144 ") + _("HOST A NETPLAY GAME"), false, [this, msgBox, game]
			{
				if (ApiSystem::getInstance()->getIpAddress() == "NOT CONNECTED")
				{
					mWindow->pushGui(new GuiMsgBox(mWindow, _("YOU ARE NOT CONNECTED TO A NETWORK"), _("OK"), nullptr));
					return;
				}
				LaunchGameOptions options;
				options.netPlayMode = SERVER;
				ViewController::get()->launch(game, options);
				msgBox->close();
			});
			msgBox->addGroup(_("OPTIONS"));
			// public announce
			auto public_announce = std::make_shared<SwitchComponent>(mWindow);
			public_announce->setState(SystemConf::getInstance()->getBool("global.netplay_public_announce"));
			msgBox->addWithLabel(_("PUBLICLY ANNOUNCE GAME"), public_announce);
			msgBox->addSaveFunc([public_announce] { SystemConf::getInstance()->setBool("global.netplay_public_announce", public_announce->getState()); });

			// passwords
			msgBox->addInputTextConfigRow(_("PLAYER PASSWORD"), "global.netplay.password", false);
			msgBox->addInputTextConfigRow(_("VIEWER PASSWORD"), "global.netplay.spectatepassword", false);
			mWindow->pushGui(msgBox);
			close(); });
	}

	setupGameActions(isImageViewer);
}
