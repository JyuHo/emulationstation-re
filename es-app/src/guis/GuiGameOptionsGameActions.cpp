// What can be done with the file of the game.
#include "guis/GuiGameOptions.h"

#include "LocaleES.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommDownload.h"
#include "views/ViewController.h"

void GuiGameOptions::download()
{
	FileData* game = mGame;
	Window* window = mWindow;
	close();
	GuiRommDownload::downloadThenRun(window, game, [window]
	    { window->displayNotificationMessage(_("GAME DOWNLOADED")); });
}

void GuiGameOptions::askToDelete()
{
	mWindow->pushGui(new GuiMsgBox(mWindow, _("THIS WILL DELETE THE ACTUAL GAME FILE(S)!\nARE YOU SURE?"), _("YES"), [this]
	    {
		deleteGame(mGame);
		close(); }, _("NO"), nullptr));
}
