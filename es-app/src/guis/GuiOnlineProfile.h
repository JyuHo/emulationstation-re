#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_PROFILE_H
#define ES_APP_GUIS_GUI_ONLINE_PROFILE_H

#include "online/OnlinePage.h"

#include <functional>
#include <string>
#include <vector>

// The player chooses their name, their avatar and its colour
class GuiOnlineProfile : public OnlinePage
{
  public:
	// "saved" is called once the page is closed, unless the player gave up
	GuiOnlineProfile(Window* window, const std::function<void()>& saved);

	std::vector<HelpPrompt> getHelpPrompts() override;

  protected:
	void draw(OnlineCanvas& canvas) override;
	void move(int x, int y) override;
	void choose() override;
	bool press(InputConfig* config, Input input) override;

  private:
	enum class Place
	{
		Name,
		Key,
		Avatars,
		Colors,
		Save
	};

	void drawCard(OnlineCanvas& canvas);
	void drawAvatars(OnlineCanvas& canvas);
	void drawColors(OnlineCanvas& canvas);
	void moveInAvatars(int x, int y);
	void moveInColors(int x, int y);
	void typeName();
	void openKey();
	void save();

	const bool mIsNew;
	const std::function<void()> mSaved;
	const std::vector<std::string> mAvatars;
	OnlineProfile mDraft;
	Place mPlace;
};

#endif   // ES_APP_GUIS_GUI_ONLINE_PROFILE_H
