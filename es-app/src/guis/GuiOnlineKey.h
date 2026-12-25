#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_KEY_H
#define ES_APP_GUIS_GUI_ONLINE_KEY_H

#include "online/OnlinePage.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

// The secret key of the player: to write it down, to type the one of another computer, to replace it, or to delete everything
class GuiOnlineKey : public OnlinePage
{
  public:
	// "changed" is called once the page is closed, when the player is not the same anymore
	GuiOnlineKey(Window* window, const std::function<void()>& changed);

  protected:
	void draw(OnlineCanvas& canvas) override;
	void move(int x, int y) override;
	void choose() override;

  private:
	struct Action
	{
		std::string name;
		std::string details;
		std::function<void()> run;
	};

	void typeKey();
	void useKey(const std::string& typed);
	void askToReplace();
	void replaceKey();
	void askToDelete();
	void deleteProfile();
	void leave();

	const std::function<void()> mChanged;
	const std::string mKey;
	std::vector<Action> mActions;
	size_t mCursor = 0;
};

#endif   // ES_APP_GUIS_GUI_ONLINE_KEY_H
