#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "guis/GuiMenu.h"

void GuiGameOptions::setupAdvancedOptions()
{
	FileData* game = mGame;

	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
	{
		auto srcSystem = game->getSourceFileData()->getSystem();

		if (game->getType() != FOLDER)
		{
			if (srcSystem->hasFeatures() || srcSystem->hasEmulatorSelection())
			{
				mHasAdvancedGameOptions = true;
				mMenu.addEntry(_("ADVANCED GAME OPTIONS"), false, [this, game]
				    {
						GuiMenu::popGameConfigurationGui(mWindow, game);
						close(); });
			}
		}
	}

	if (game->getType() == FOLDER)
		mMenu.addEntry(_("EDIT FOLDER METADATA"), false, std::bind(&GuiGameOptions::openMetaDataEd, this));
	else
		mMenu.addEntry(_("EDIT THIS GAME'S METADATA"), false, std::bind(&GuiGameOptions::openMetaDataEd, this));
}
