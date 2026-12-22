#pragma once
#ifndef ES_APP_GUIS_GUI_GAME_OPTIONS_H
#define ES_APP_GUIS_GUI_GAME_OPTIONS_H

#include "components/MenuComponent.h"
#include "components/OptionListComponent.h"
#include "FileData.h"
#include "GuiComponent.h"

class IGameListView;
class SystemData;

class GuiGameOptions : public GuiComponent
{
  public:
	GuiGameOptions(Window* window, FileData* game);
	~GuiGameOptions() override;

	bool input(InputConfig* config, Input input) override;
	std::vector<HelpPrompt> getHelpPrompts() override;
	HelpStyle getHelpStyle() override;

	static std::vector<std::string> gridSizes;

	void close();

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;

  private:
	void setupHeader();
	void setupVersionsSection();
	void setupMediaSection();
	void setupAchievementsEntry(bool hasCheevos);
	void setupGameSection(bool isImageViewer);
	void setupGameActions(bool isImageViewer);
	void setupZaparooSection(bool hasZaparoo);
	void setupCollectionsSection(bool isCustomCollection);
	void addToCustomCollectionDialog(FileData* game);
	void setupOptionsSection(bool isImageViewer, bool isCustomCollection);
	void setupAdvancedOptions();
	void setupSize();

	static void deleteGame(FileData* file);

	inline void addSaveFunc(const std::function<void()>& func)
	{
		mSaveFuncs.push_back(func);
	};
	void openMetaDataEd();

	std::string getCustomCollectionName();
	void deleteCollection();

	MenuComponent mMenu;

	FileData* mGame;
	SystemData* mSystem;
	IGameListView* getGamelist();

	bool mHasAdvancedGameOptions;

	std::vector<std::function<void()>> mSaveFuncs;
};

#endif   // ES_APP_GUIS_GUI_GAME_OPTIONS_H
