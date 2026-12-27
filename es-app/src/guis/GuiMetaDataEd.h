#pragma once
#ifndef ES_APP_GUIS_GUI_META_DATA_ED_H
#define ES_APP_GUIS_GUI_META_DATA_ED_H

#include "components/ComponentGrid.h"
#include "components/ComponentList.h"
#include "components/NinePatchComponent.h"
#include "scrapers/Scraper.h"
#include "GuiComponent.h"
#include "MetaData.h"

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

class TextComponent;
enum EsMetadataEditor : uint8_t;

class GuiMetaDataEd : public GuiComponent
{
  public:
	GuiMetaDataEd(Window* window, MetaDataList* md, ScraperSearchParams params, std::function<void()> savedCallback, std::function<void()> deleteFunc);

	bool input(InputConfig* config, Input input) override;
	void onSizeChanged() override;
	std::vector<HelpPrompt> getHelpPrompts() override;

	bool hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult = nullptr) override;
	bool onMouseClick(int button, bool pressed, int x, int y) override;

  private:
	void setupFrame();
	void setupRows();
	void addRow(const MetaDataDecl& decl, EsMetadataEditor editor);
	void addList(ComponentListRow& row, const MetaDataDecl& decl, bool isGenres);
	void addValue(ComponentListRow& row, const MetaDataDecl& decl, EsMetadataEditor editor, float height);
	void addPath(ComponentListRow& row, const MetaDataDecl& decl, EsMetadataEditor editor);
	void addText(ComponentListRow& row, const MetaDataDecl& decl, bool isMultiLine);
	void follow(const MetaDataDecl& decl, const std::shared_ptr<GuiComponent>& shown);
	std::shared_ptr<GuiComponent> addLabel(ComponentListRow& row, const MetaDataDecl& decl, EsMetadataEditor editor);
	std::shared_ptr<GuiComponent> addTextWithArrow(ComponentListRow& row);
	void setupButtons();
	void setupNavigation();
	void centerWindow();

	// A row of the page. The rules are in Rust: rust/es-utils/src/metadata_editor.rs
	struct Row
	{
		MetaDataId id;
		std::function<std::string()> value;
		std::function<void(const std::string& value)> show;
	};
	bool isChanged(const Row& row) const;

	void save(const std::function<void()>& done);   // may ask something before
	void keep(const std::set<std::string>& filesToCopy);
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

	std::vector<Row> mRows;
	MetaDataList* mMetaData;
	std::function<void()> mSavedCallback;
	std::function<void()> mDeleteFunc;

	std::string mScrappedPk2;
};

#endif   // ES_APP_GUIS_GUI_META_DATA_ED_H
