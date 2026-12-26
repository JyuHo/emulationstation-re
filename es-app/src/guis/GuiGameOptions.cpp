#include "GuiGameOptions.h"

GuiGameOptions::GuiGameOptions(Window* window, FileData* game)
    : GuiComponent(window),
      mMenu(window, game->getName())
{
	mHasAdvancedGameOptions = false;

	mGame = game;
	mSystem = game->getSystem();

	setupHeader();
	setupVersionsSection();
	addEntries();
	setupSize();
}

GuiGameOptions::~GuiGameOptions()
{
	mWindow->unregisterPostedFunctions(this);   // a pending reopen on another version

	if (mSystem == nullptr)
		return;

	for (const auto& saveFunc : mSaveFuncs)
		saveFunc();
}
