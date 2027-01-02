#pragma once
#ifndef ES_APP_VERSUS_VERSUS_PLAY_H
#define ES_APP_VERSUS_VERSUS_PLAY_H

#include "LaunchFollower.h"
#include "es_rust.h"
#include "versus/VersusMatch.h"

// The launch of a match: tells the players who won, then shows the result. There is none when they are on the same side.
class VersusPlay : public LaunchFollower
{
  public:
	VersusPlay(Window* window, std::shared_ptr<const VersusMatch> match);
	~VersusPlay() override;
	VersusPlay(const VersusPlay&) = delete;
	VersusPlay& operator=(const VersusPlay&) = delete;

	bool start(const es::launcher::Launch* launch) override;
	void finish() override;
	void show() const override;

  private:
	Window* mWindow;
	std::shared_ptr<const VersusMatch> mMatch;
	EsVersusWatch* mWatch = nullptr;
	EsVersusScore mScore{};
};

#endif   // ES_APP_VERSUS_VERSUS_PLAY_H
