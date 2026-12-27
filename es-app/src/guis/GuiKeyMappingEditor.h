#pragma once

#include <map>
#include <string>
#include <vector>

#include "GuiComponent.h"
#include "KeyboardMapping.h"
#include "components/ComponentGrid.h"
#include "components/ComponentList.h"
#include "components/ComponentTab.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"

template <typename T>
class OptionListComponent;
struct EsKeyRow;

// Editor for the pad-to-keyboard mapping. One tab per player holds the list of
// actions; each row edits the targets, the description or deletes the mapping.
class GuiKeyMappingEditor : public GuiComponent
{
  public:
	GuiKeyMappingEditor(Window* window, IKeyboardMapContainer* mapping, bool editable);
	~GuiKeyMappingEditor() override;

	bool input(InputConfig* config, Input input) override;
	void save();
	void deleteMapping();
	void close();

	std::vector<HelpPrompt> getHelpPrompts() override;
	void onSizeChanged() override;

  private:
	void setupUI();
	void updateHelpPrompts();
	void loadList(bool restoreIndex = true);

	void addRow(const EsKeyRow& row, bool& hasCombinations);
	void addMouseRow();
	void chooseKeys(const std::string& buttons, const std::set<std::string>& keys);
	void editDescription(const std::string& buttons);
	void follow(bool isChanged);   // of the mappings

	void centerWindow();

	NinePatchComponent mBackground;
	ComponentGrid mGrid;

	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mSubtitle;

	std::shared_ptr<ComponentList> mList;

	std::shared_ptr<ComponentGrid> mHeaderGrid;
	std::shared_ptr<ComponentGrid> mButtonGrid;

	std::shared_ptr<ComponentTab> mTabs;

	KeyMappingFile mMapping;
	std::map<std::string, std::string> mDescriptions;   // of the rows that have a key

	size_t mPlayer;
	bool mDirty;

	bool mEditable;
};
