#pragma once
#ifndef ES_CORE_GUIS_GUI_INPUT_CONFIG_H
#define ES_CORE_GUIS_GUI_INPUT_CONFIG_H

#include "components/BusyComponent.h"
#include "components/ComponentGrid.h"
#include "components/NinePatchComponent.h"
#include "GuiComponent.h"

#include <cstdint>
#include <vector>

class ComponentList;
class TextComponent;
struct EsInputConfig;
struct EsInputConfigRow;
struct EsInputConfigRowChange;

struct InputConfigStructure
{
	std::string name;
	bool skippable;
	std::string dispName;
	std::string icon;
};

class GuiInputConfig : public GuiComponent
{
  public:
	// Controller remapping dialog. It builds one row per input, captures the next
	// button/axis for the selected row and saves the device configuration on OK.
	// The rules and the capture state are in Rust: rust/es-utils/src/input_config.rs
	GuiInputConfig(Window* window, InputConfig* target, bool reconfigureAll, const std::function<void()>& okCallback);
	~GuiInputConfig() override;

	void update(int deltaTime) override;

	void onSizeChanged() override;

  private:
	bool handleRowInput(int row, InputConfig* config, Input input);
	void applyInitialChanges();
	void applyChange(const EsInputConfigRowChange* change);

	bool hasHotkey();
	void setSelectAsHotkey();
	void disableHotkey();

	static void addRow(void* out, const EsInputConfigRow* row) noexcept;
	static void addChange(void* out, const EsInputConfigRowChange* change) noexcept;
	static void stopScrolling(void* out) noexcept;
	static int32_t moveCursor(void* out) noexcept;

	NinePatchComponent mBackground;
	ComponentGrid mGrid;

	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mSubtitle1;
	std::shared_ptr<TextComponent> mSubtitle2;
	std::shared_ptr<ComponentList> mList;
	std::vector<std::shared_ptr<TextComponent>> mMappings;
	std::shared_ptr<ComponentGrid> mButtonGrid;

	EsInputConfig* mState;
	InputConfig* mTargetConfig;

	BusyComponent mBusyAnim;

	void setupInputList();
	void setupButtons(const std::function<void()>& okCallback);
	std::vector<InputConfigStructure> GUI_INPUT_CONFIG_LIST;
};

#endif   // ES_CORE_GUIS_GUI_INPUT_CONFIG_H
