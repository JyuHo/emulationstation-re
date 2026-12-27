#pragma once

#include <string>
#include <vector>

#include "GuiComponent.h"
#include "KeyMappingEditorTypes.h"
#include "KeyboardMapping.h"
#include "components/ComponentGrid.h"
#include "components/ComponentList.h"
#include "components/ComponentTab.h"
#include "components/NinePatchComponent.h"
#include "components/TextComponent.h"

template <typename T>
class OptionListComponent;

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
	void initMappingNames();
	void setupUI();
	void updateHelpPrompts();
	void loadList(bool restoreIndex = true);

	// loadList() is split into three passes: declared actions, unknown
	// multi-trigger combinations and the mouse cursor option.
	void addMappingRows(int& index, bool& combinationsAdded, const std::string& mouseMapping, int selectedIndex);
	void addUnknownMappingRows(bool& combinationsAdded, int selectedIndex, bool last);
	void addMouseMappingRow(int selectedIndex, bool last, const std::string& mouseMapping);
	MappingInfo buildMappingInfo(const KeyMappingFile::KeyMapping& mapping) const;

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

	int mPlayer;
	bool mDirty;

	std::vector<MappingInfo> mMappingNames;

	bool mEditable;
};
