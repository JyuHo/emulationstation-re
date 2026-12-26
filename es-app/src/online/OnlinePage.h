#pragma once
#ifndef ES_APP_ONLINE_ONLINE_PAGE_H
#define ES_APP_ONLINE_ONLINE_PAGE_H

#include "GuiComponent.h"
#include "online/OnlineCanvas.h"
#include "online/OnlineColor.h"
#include "online/OnlineProfile.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

class OnlineFilter;

// A page that takes the whole screen. The ones who use it draw it, and say what the buttons do.
class OnlinePage : public GuiComponent
{
  public:
	explicit OnlinePage(Window* window);

	bool input(InputConfig* config, Input input) override;
	void render(const Transform4x4f& parentTrans) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  protected:
	// Called for each frame
	virtual void draw(OnlineCanvas& canvas) = 0;
	// The directions: -1, 0 or 1
	virtual void move(int x, int y) = 0;
	// The button that accepts, or a click on what is chosen
	virtual void choose() = 0;
	// Closes the page, unless it has something else to leave first
	virtual void back();
	// For the other buttons. True when it is used
	virtual bool press(InputConfig* config, Input input);

	void drawHeader(OnlineCanvas& canvas, const std::string& title) const;
	static void drawPlayer(OnlineCanvas& canvas, const OnlineProfile& profile, float right);
	// A line of a menu, with what it does below its name
	static void drawAction(OnlineCanvas& canvas, const OnlineArea& area, const std::string& name, const std::string& details, bool isChosen);

	// For the pages with a filter: the genres at the top, and the shoulder buttons that change them
	void drawFilter(OnlineCanvas& canvas, const OnlineFilter& filter);
	bool pressFilter(InputConfig* config, Input input, const OnlineFilter& filter);
	void addFilterPrompt(std::vector<HelpPrompt>& prompts, const OnlineFilter& filter);
	virtual void showGenre(size_t genre) {}

	// Reads who the player is again
	void readProfile();

	// While drawing: what a click does there
	void onClick(const OnlineArea& area, const std::function<void()>& action);

  private:
	struct Zone
	{
		Renderer::Rect place;
		std::function<void()> action;
	};

	std::optional<OnlineProfile> mProfile;
	OnlineCanvas mCanvas;
	std::vector<Zone> mZones;
};

#endif   // ES_APP_ONLINE_ONLINE_PAGE_H
