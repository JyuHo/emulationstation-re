// Population of the netplay list: the LAN games first, then the lobby games whose core is
// available, and the unavailable ones when the setting asks for them. The cursor is reset after a
// refresh, and an empty list still gets a row so that the screen is not blank.
#include "guis/GuiNetPlay.h"
#include "guis/GuiNetPlayEntry.h"

#include "LocaleES.h"
#include "Settings.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

bool GuiNetPlay::populateList()
{
	bool groupAvailable = false;

	bool netPlayShowMissingGames = Settings::NetPlayShowMissingGames();

	if (std::any_of(mLanEntries.cbegin(), mLanEntries.cend(), [](const LobbyAppEntry& game)
	        { return game.fileData != nullptr; }))
	{
		mList->addGroup(_("LAN GAMES"), true);

		for (auto game : mLanEntries)
		{
			if (game.fileData == nullptr)
				continue;

			ComponentListRow row;
			row.addElement(std::make_shared<NetPlayLobbyListEntry>(mWindow, game), true);

			if (game.fileData != nullptr)
				row.makeAcceptInputHandler([this, game]
				    { launchGame(game); });

			mList->addRow(row);
		}
	}

	mLanRows = mList->size();

	for (auto& game : mLobbyEntries)
	{
		if (game.fileData == nullptr)
			continue;

		if (!netPlayShowMissingGames && !game.coreExists)
			continue;

		if (!groupAvailable)
		{
			if (netPlayShowMissingGames)
				mList->addGroup(_("AVAILABLE GAMES"), true);
			else
				mList->addGroup(_("ONLINE GAMES"), true);

			groupAvailable = true;
		}

		ComponentListRow row;
		row.addElement(std::make_shared<NetPlayLobbyListEntry>(mWindow, game), true);

		if (game.fileData != nullptr)
			row.makeAcceptInputHandler([this, game]
			    { launchGame(game); });

		mList->addRow(row);
	}

	if (netPlayShowMissingGames)
	{
		bool groupUnavailable = false;

		for (auto& game : mLobbyEntries)
		{
			if (game.fileData != nullptr)
				continue;

			if (!groupUnavailable)
			{
				mList->addGroup(_("UNAVAILABLE GAMES"), true);
				groupUnavailable = true;
			}

			ComponentListRow row;
			row.addElement(std::make_shared<NetPlayLobbyListEntry>(mWindow, game), true);
			mList->addRow(row);
		}
	}

	if (mList->size() == 0)
	{
		ComponentListRow row;
		auto empty = std::make_shared<TextComponent>(mWindow);
		empty->setText(_("NO GAMES FOUND"));
		row.addElement(empty, true);
		mList->addRow(row);

		mGrid.moveCursor(Vector2i(0, 1));
	}

	return true;
}
