#pragma once
#ifndef ES_APP_GUIS_GUI_ROMM_SAVES_H
#define ES_APP_GUIS_GUI_ROMM_SAVES_H

#include <functional>

class FileData;
class Window;

// Save sync dialogs: synchronize before a launch and let the player choose a side on a conflict.
class GuiRommSaves
{
  public:
	// Syncs the game's saves, asks about conflicts, then onReady (not called when the player cancels).
	static void checkThenRun(Window* window, FileData* game, const std::function<void()>& onReady);
};

#endif   // ES_APP_GUIS_GUI_ROMM_SAVES_H
