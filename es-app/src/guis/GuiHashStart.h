#pragma once

#ifndef ES_APP_GUIS_GUI_HASH_START_H
#define ES_APP_GUIS_GUI_HASH_START_H

#include "components/MenuComponent.h"
#include "ThreadedHasher.h"

template <typename T>
class OptionListComponent;
class SystemData;

// The page that chooses the games to index, for NetPlay or for the achievements
class GuiHashStart : public GuiComponent
{
public:
	GuiHashStart(Window* window, ThreadedHasher::HasherType type);

	bool input(InputConfig* config, Input input) override;

	std::vector<HelpPrompt> getHelpPrompts() override;

private:	
	void start();

	ThreadedHasher::HasherType mType;
	std::shared_ptr< OptionListComponent<bool> > mFilters;
	std::shared_ptr<OptionListComponent<SystemData*>> mSystems;

	MenuComponent mMenu;
};

#endif // ES_APP_GUIS_GUI_SCRAPER_START_H
