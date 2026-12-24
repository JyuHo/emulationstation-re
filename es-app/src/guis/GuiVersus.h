#pragma once
#ifndef ES_APP_GUIS_GUI_VERSUS_H
#define ES_APP_GUIS_GUI_VERSUS_H

#include "guis/GuiSettings.h"
#include "versus/VersusMatch.h"

#include <memory>
#include <string>

class FileData;

// What the pages of a match share
namespace GuiVersus
{
	// After a game: how many matches each player won
	void showScore(Window* window, const VersusMatch& match, const EsVersusScore& score);

	// Closes the pages, then starts the game
	void play(Window* window, FileData* game, const std::shared_ptr<const VersusMatch>& match);

	void showError(Window* window, const std::string& message);
}   // namespace GuiVersus

// The code to give to the friend, and how they reach this computer
class GuiVersusHost : public GuiSettings
{
  public:
	// Reads the game and the core first
	static void show(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game);

  private:
	GuiVersusHost(Window* window, const std::shared_ptr<const VersusMatch>& match, const std::string& code, FileData* game);
};

// Finds the match of a code, checks that both players have the same files, then joins it
namespace GuiVersusJoin
{
	void ask(Window* window);   // for the code
	void show(Window* window, const std::string& typed);
}

#endif   // ES_APP_GUIS_GUI_VERSUS_H
