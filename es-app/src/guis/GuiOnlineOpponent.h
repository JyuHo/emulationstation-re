#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_OPPONENT_H
#define ES_APP_GUIS_GUI_ONLINE_OPPONENT_H

#include "online/OnlinePage.h"
#include "versus/VersusOffer.h"
#include "versus/VersusSearch.h"

#include <memory>

// An opponent was found while the player did something else: do they want to play now?
class GuiOnlineOpponent : public OnlinePage
{
  public:
	static void show(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer);

	void update(int deltaTime) override;

  protected:
	void draw(OnlineCanvas& canvas) override;
	void move(int x, int y) override;
	void choose() override;
	void back() override;

  private:
	static constexpr int PATIENCE = 25000;   // as in VersusOffer.cpp

	GuiOnlineOpponent(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer);

	void drawSides(OnlineCanvas& canvas) const;
	void drawQuestion(OnlineCanvas& canvas);
	void accept();

	std::shared_ptr<VersusSearch> mSearch;
	std::shared_ptr<VersusAnswer> mAnswer;
	const OnlineProfile mPlayer;
	int mTime = 0;   // since the question, in milliseconds
	bool mWillPlay = true;
};

#endif   // ES_APP_GUIS_GUI_ONLINE_OPPONENT_H
