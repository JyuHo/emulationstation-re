#pragma once
#ifndef ES_APP_GUIS_GUI_NETPLAY_ENTRY_H
#define ES_APP_GUIS_GUI_NETPLAY_ENTRY_H

#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "guis/GuiNetPlay.h"

// One row of the netplay lobby: the game image, its name (or the lobby name), the player and
// country, the core and version, and the markers for a different ROM, a missing core or a
// password. A game without a local file is dimmed.
class NetPlayLobbyListEntry : public ComponentGrid
{
  public:
	NetPlayLobbyListEntry(Window* window, LobbyAppEntry& entry);

	LobbyAppEntry& getEntry();
	void setColor(unsigned int color) override;

  private:
	std::shared_ptr<ImageComponent> mImage;

	std::shared_ptr<TextComponent> mText;
	std::shared_ptr<TextComponent> mSubstring;
	std::shared_ptr<TextComponent> mDetails;
	std::shared_ptr<TextComponent> mLockInfo;

	LobbyAppEntry mEntry;
};

#endif   // ES_APP_GUIS_GUI_NETPLAY_ENTRY_H
