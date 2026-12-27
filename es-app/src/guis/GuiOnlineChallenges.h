#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_CHALLENGES_H
#define ES_APP_GUIS_GUI_ONLINE_CHALLENGES_H

#include "challenges/Challenges.h"
#include "online/OnlineFilter.h"
#include "online/OnlinePage.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

class FileData;

// One challenge at a time, with its best scores
class GuiOnlineChallenges : public OnlinePage
{
  public:
	// Asks the server for the list first, when there is one
	static void show(Window* window);

	std::vector<HelpPrompt> getHelpPrompts() override;

  protected:
	void draw(OnlineCanvas& canvas) override;
	void move(int x, int y) override;
	void choose() override;
	bool press(InputConfig* config, Input input) override;
	void showGenre(size_t genre) override;

  private:
	static std::vector<std::string> genres(const std::vector<std::shared_ptr<const Challenge>>& challenges);
	GuiOnlineChallenges(Window* window, const Challenges::List& list);

	struct Row
	{
		std::string rank;
		std::string name;
		std::string score;
		bool isPlayer = false;
	};

	// What the page shows, read when the player comes to it
	struct Details
	{
		FileData* game = nullptr;
		bool isRunning = false;
		Challenges::Ranking ranking;
		std::vector<ChallengeRun> runs;
		std::vector<Row> rows;
		std::string rank;
		bool isRanking = false;   // or the scores of the player only
	};

	void open(size_t index);
	void read(const Challenges::Ranking& ranking);
	void addRanking();
	void addOfficialRanking();
	void addServerRanking();
	void addRuns();
	void showScores();

	void drawChallenge(OnlineCanvas& canvas, const Challenge& challenge);
	void drawRows(OnlineCanvas& canvas) const;
	void drawResults(OnlineCanvas& canvas) const;

	const Challenges::List mList;
	OnlineFilter mFilter;
	size_t mCursor = 0;
	Details mDetails;
	std::map<size_t, Challenges::Ranking> mRankings;
};

#endif   // ES_APP_GUIS_GUI_ONLINE_CHALLENGES_H
