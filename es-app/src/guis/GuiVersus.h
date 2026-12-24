#pragma once
#ifndef ES_APP_GUIS_GUI_VERSUS_H
#define ES_APP_GUIS_GUI_VERSUS_H

#include "guis/GuiSettings.h"
#include "versus/VersusMatch.h"
#include "versus/VersusPlayers.h"

#include <memory>
#include <string>

class FileData;

// The games that can be played against somebody, and the code to join one
class GuiVersus : public GuiSettings
{
  public:
	explicit GuiVersus(Window* window);

	void update(int deltaTime) override;

	// After a game: how many matches each player won
	static void showScore(Window* window, const VersusMatch& match, const EsVersusScore& score);

	// Closes the pages, then starts the game
	static void play(Window* window, FileData* game, const std::shared_ptr<const VersusMatch>& match);

	static void showError(Window* window, const std::string& message);

  private:
	void addJoin();
	void addGames();

	VersusPlayers mPlayers;
};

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
	void show(Window* window, const std::string& typed);
}

#endif   // ES_APP_GUIS_GUI_VERSUS_H
