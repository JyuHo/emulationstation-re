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

// One challenge: what to do, the button to play, the runs of the player and the ranking
class GuiChallenge : public GuiSettings
{
  public:
	// "news" is what the last game gave, at the top of the page. Sends the scores first, when there is a server.
	static void show(Window* window, const std::shared_ptr<const Challenge>& challenge, const std::string& news = "");

	// What to say about a game that has just been closed
	static std::string describe(const EsChallengeSession& session);

  private:
	GuiChallenge(Window* window, const std::shared_ptr<const Challenge>& challenge, const Challenges::Ranking& ranking, const std::string& news);

	void addPlay();
	void addRuns();
	void addRanking();
	void play(FileData* game);

	std::shared_ptr<const Challenge> mChallenge;
	Challenges::Ranking mRanking;
};

class GuiChallengesSettings : public GuiSettings
{
  public:
	explicit GuiChallengesSettings(Window* window);
};

#endif   // ES_APP_GUIS_GUI_CHALLENGES_H
