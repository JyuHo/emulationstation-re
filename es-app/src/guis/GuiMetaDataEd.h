#pragma once
#ifndef ES_APP_GUIS_GUI_META_DATA_ED_H
#define ES_APP_GUIS_GUI_META_DATA_ED_H

#include "components/ComponentGrid.h"
#include "components/ComponentList.h"
#include "components/NinePatchComponent.h"
#include "scrapers/Scraper.h"
#include "GuiComponent.h"
#include "MetaData.h"

class TextComponent;
template <typename T>
class OptionListComponent;

class GuiMetaDataEd : public GuiComponent
{
  public:
	GuiMetaDataEd(Window* window, MetaDataList* md, const std::vector<MetaDataDecl>& mdd, ScraperSearchParams params,
	    const std::string& header, std::function<void()> savedCallback, std::function<void()> deleteFunc, FileData* file);

	bool input(InputConfig* config, Input input) override;
	void onSizeChanged() override;
	std::vector<HelpPrompt> getHelpPrompts() override;

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;

  private:
	void setupFrame();
	void buildRows(FileData* file);
	void addEmulatorRow(const MetaDataDecl& decl, FileData* file);
	void addCoreRow(const MetaDataDecl& decl);
	void addTagsRow(const MetaDataDecl& decl);
	void addGenresRow(const MetaDataDecl& decl);
	void addStandardRow(const MetaDataDecl& decl);
	std::shared_ptr<GuiComponent> createPathEditor(ComponentListRow& row, const MetaDataDecl& decl, const std::shared_ptr<TextComponent>& label);
	std::shared_ptr<GuiComponent> createTextEditor(ComponentListRow& row, const MetaDataDecl& decl, const std::shared_ptr<TextComponent>& label);
	void setupButtons();
	void setupNavigation();
	void centerWindow();

	bool isStatistic(const std::string& name);

	// What the game would keep of the value of a row
	std::string valueOf(const std::shared_ptr<GuiComponent>& editor) const;
	bool isChanged(const std::string& key, const std::string& value) const;
	void addScrapedGenres(const std::string& ids);

	bool save();
	void fetch();
	void fetchDone(const ScraperSearchResult& result);
	void close(bool closeAllWindows);

	NinePatchComponent mBackground;
	ComponentGrid mGrid;

	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mSubtitle;
	std::shared_ptr<ComponentGrid> mHeaderGrid;
	std::shared_ptr<ComponentList> mList;
	std::shared_ptr<ComponentGrid> mButtons;

	ScraperSearchParams mScraperParams;

	std::vector<std::shared_ptr<GuiComponent>> mEditors;
	std::shared_ptr<OptionListComponent<std::string>> mEmulChoice;
	std::shared_ptr<OptionListComponent<std::string>> mCoreChoice;

	std::vector<MetaDataDecl> mMetaDataDecl;
	MetaDataList* mMetaData;
	std::function<void()> mSavedCallback;
	std::function<void()> mDeleteFunc;

	std::string mScrappedPk2;
};

#endif   // ES_APP_GUIS_GUI_META_DATA_ED_H
