#pragma once
#ifndef ES_APP_GUIS_GUI_VERSUS_SEARCH_H
#define ES_APP_GUIS_GUI_VERSUS_SEARCH_H

#include "guis/GuiLoading.h"
#include "versus/VersusSearch.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class FileData;

// What a search ends with: a match to start, a reason, or neither when the player gave up
struct VersusSearchResult
{
	bool isRefused = false;   // by the opponent
	std::shared_ptr<VersusMatch> match;
	std::string error;
};

// Shows a search while it works, then starts the match. The player can give up.
class GuiVersusSearch : public GuiLoading<VersusSearchResult>
{
  public:
	using Result = VersusSearchResult;
	using Work = std::function<void(const VersusProgress& progress, Result& result)>;

	static void open(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const Work& work);

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

  private:
	using Cancelled = std::shared_ptr<std::atomic<bool>>;

	GuiVersusSearch(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game, const Work& work, const Cancelled& isCancelled);

	Cancelled mIsCancelled;
};

#endif   // ES_APP_GUIS_GUI_VERSUS_SEARCH_H
