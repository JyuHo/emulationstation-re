#pragma once
#ifndef ES_APP_GUIS_GUI_VERSUS_FOUND_H
#define ES_APP_GUIS_GUI_VERSUS_FOUND_H

#include "guis/GuiMsgBox.h"
#include "versus/VersusOffer.h"
#include "versus/VersusSearch.h"

#include <memory>

// An opponent was found while the player did something else: do they want to play now?
class GuiVersusFound : public GuiMsgBox
{
  public:
	static void show(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer);

	void update(int deltaTime) override;

  private:
	GuiVersusFound(Window* window, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer);

	std::shared_ptr<VersusAnswer> mAnswer;
};

#endif   // ES_APP_GUIS_GUI_VERSUS_FOUND_H
