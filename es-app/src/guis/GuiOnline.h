#pragma once
#ifndef ES_APP_GUIS_GUI_ONLINE_H
#define ES_APP_GUIS_GUI_ONLINE_H

#include "es_rust_ui_more.h"
#include "online/OnlinePage.h"
#include "versus/VersusPlayers.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The home of ES-ONLINE: a wide panel for what is chosen, and a narrow one for each of the others
class GuiOnline : public OnlinePage
{
  public:
	// Somebody new chooses their name first
	static void show(Window* window);

	void update(int deltaTime) override;
	void topWindow(bool isTop) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  protected:
	void draw(OnlineCanvas& canvas) override;
	void move(int x, int y) override;
	void choose() override;
	bool press(InputConfig* config, Input input) override;

  private:
	explicit GuiOnline(Window* window);

	struct Panel
	{
		std::string name;
		std::string details;
		unsigned int color;
		std::function<void(OnlineCanvas&, const OnlineArea&)> drawPicture;
		std::function<void()> open;
	};

	void addPanels();
	void drawPanel(OnlineCanvas& canvas, const Panel& panel, const EsOnlineHomePanel& layout);
	void openProfile();
	void openSettings();

	std::vector<Panel> mPanels;
	std::vector<float> mOpenness;   // from 0 to 1, for each panel
	size_t mCursor = 0;
	std::vector<std::shared_ptr<const Versus>> mGames;
	VersusPlayers mPlayers;
	std::string mWaiting;
};

#endif   // ES_APP_GUIS_GUI_ONLINE_H
