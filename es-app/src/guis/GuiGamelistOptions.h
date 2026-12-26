#pragma once
#ifndef ES_APP_GUIS_GUI_GAME_LIST_OPTIONS_H
#define ES_APP_GUIS_GUI_GAME_LIST_OPTIONS_H

#include "components/MenuComponent.h"
#include "components/OptionListComponent.h"
#include "FileData.h"
#include "GuiComponent.h"

class IGameListView;
struct EsMenuEntry;
class SystemData;

class GuiGamelistOptions : public GuiComponent
{
  public:
	GuiGamelistOptions(Window* window, IGameListView* gamelist, SystemData* system, bool showGridFeatures = false);
	~GuiGamelistOptions() override;

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;
	HelpStyle getHelpStyle() override;

	static std::vector<std::string> gridSizes;

	bool onMouseClick(int button, bool pressed, int x, int y) override;

  private:
	// What is true of the list, and the entries that Rust gives for it
	bool isRealGame() const;
	uint32_t facts();
	void addEntries();
	void addMenuEntry(const EsMenuEntry& entry);

	// The rows made here
	void addTextFilterToMenu();
	void addFilters();
	void addJumpToLetterRow();
	void addSortRow();
	void addCollectionFilters();
	void setupViewStyles();

	// What the entries do
	void resetFilters();
	void selectRandomGame();
	void openGamelistFilter();
	void jumpToLetter();
	void editCollectionFilters();
	void createNewCollectionFilter();
	void createCollection(const std::string& inName);
	void deleteCollection();

	std::string getCustomCollectionName();

	MenuComponent mMenu;

	typedef OptionListComponent<std::string> LetterList;
	std::shared_ptr<LetterList> mJumpToLetterList;

	typedef OptionListComponent<unsigned int> SortList;
	std::shared_ptr<SortList> mListSort;

	std::shared_ptr<GuiComponent> mTextFilter;

	std::shared_ptr<OptionListComponent<std::string>> mViewMode;

	SystemData* mSystem;
	SystemData* getOptionsSystem();
	FileData* mCursor;   // the game chosen when the menu opens
	IGameListView* getGamelist();
	bool fromPlaceholder;
	bool mFiltersChanged;

	IGameListView* mGamelist;
};

#endif   // ES_APP_GUIS_GUI_GAME_LIST_OPTIONS_H
