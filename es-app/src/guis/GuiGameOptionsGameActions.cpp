#include "guis/GuiGameOptions.h"

#include "FileFilterIndex.h"
#include "LocaleES.h"
#include "views/UIModeController.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommDownload.h"
#include "views/ViewController.h"

void GuiGameOptions::setupGameActions(bool isImageViewer)
{
	FileData* game = mGame;
	if (game == nullptr)
		return;

	SystemData* all = SystemData::getSystem("all");
	if (all != nullptr && game != nullptr && game->getType() != FOLDER && !isImageViewer)
	{
		mMenu.addEntry(_("FIND SIMILAR GAMES..."), false, [this, game, all]
		    {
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
				delete copyOfIndex;
			});

			close(); });
	}

	if (game->isRemote())
	{
		mMenu.addEntry(_("DOWNLOAD FROM ROMM"), false, [this, game]
		    {
			Window* window = mWindow;
			close();
			GuiRommDownload::downloadThenRun(window, game, [window] { window->displayNotificationMessage(_("GAME DOWNLOADED")); }); });
	}
	else if (UIModeController::getInstance()->isUIModeFull())
	{
		mMenu.addEntry(isImageViewer ? _("DELETE ITEM") : _("DELETE GAME"), false, [this, game]
		    { mWindow->pushGui(new GuiMsgBox(mWindow, _("THIS WILL DELETE THE ACTUAL GAME FILE(S)!\nARE YOU SURE?"), _("YES"), [this, game]
			      {
					deleteGame(game);
					close(); }, _("NO"), nullptr)); });
	}
}
