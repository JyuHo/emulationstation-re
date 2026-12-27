#pragma once
#ifndef ES_APP_GUIS_GUI_CHALLENGE_H
#define ES_APP_GUIS_GUI_CHALLENGE_H

#include "challenges/Challenges.h"
#include "es_rust.h"
#include "guis/GuiSettings.h"

#include <memory>
#include <string>

// One challenge: what to do, the button to play, the runs of the player and the ranking
class GuiChallenge : public GuiSettings
{
  public:
	// "news" is what the last game gave, at the top of the page. Sends the scores first, when there is a server.
	static void show(Window* window, const std::shared_ptr<const Challenge>& challenge, const std::string& news = "");

	// What to say about a game that has just been closed
	static std::string describe(const Challenge& challenge, const EsChallengeSession& session);

	// Checks the game first, then closes the pages and starts it. The scores tell the player their rank while they play.
	static void play(Window* window, const std::shared_ptr<const Challenge>& challenge, FileData* game, const Challenges::Ranking& ranking);

  private:
	GuiChallenge(Window* window, const std::shared_ptr<const Challenge>& challenge, const Challenges::Ranking& ranking, const std::string& news);

	void addPlay();
	void addRuns();
	void addRanking();

	std::shared_ptr<const Challenge> mChallenge;
	Challenges::Ranking mRanking;
};

#endif   // ES_APP_GUIS_GUI_CHALLENGE_H
