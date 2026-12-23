#pragma once
#ifndef ES_APP_GUIS_GUI_CHALLENGES_H
#define ES_APP_GUIS_GUI_CHALLENGES_H

#include "challenges/Challenges.h"
#include "guis/GuiSettings.h"

#include <memory>
#include <string>

// The list of the challenges
class GuiChallenges : public GuiSettings
{
  public:
	// Asks the server for the list first, when there is one
	static void show(Window* window);

  private:
	GuiChallenges(Window* window, const Challenges::List& list);
};

class GuiChallengesSettings : public GuiSettings
{
  public:
	explicit GuiChallengesSettings(Window* window);
};

#endif   // ES_APP_GUIS_GUI_CHALLENGES_H
