#pragma once
#ifndef ES_APP_GUIS_GUI_VERSUS_GAME_H
#define ES_APP_GUIS_GUI_VERSUS_GAME_H

#include "guis/GuiSettings.h"
#include "versus/Versus.h"

#include <memory>

class FileData;

// The ways to play one game
class GuiVersusGame : public GuiSettings
{
  public:
	GuiVersusGame(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game);
};

#endif   // ES_APP_GUIS_GUI_VERSUS_GAME_H
