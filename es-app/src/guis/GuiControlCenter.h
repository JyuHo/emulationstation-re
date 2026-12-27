#pragma once

#include "ControlCenterSaveState.h"
#include "GuiComponent.h"
#include "es_rust_panel_state.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class ImageComponent;
class TextComponent;

// The side panel shown over a running game by ControlCenter: volume, save states, quit and
// resume. It is drawn on the transparent ES window, so the game stays visible behind it. What
// the buttons do is decided in Rust (rust/es-utils/src/side_panel_state.rs).
class GuiControlCenter : public GuiComponent
{
  public:
	struct Actions
	{
		std::function<void(int)> volume;
		std::function<void()> quit;
		std::function<void(int)> loadState;
		std::function<void(int)> deleteState;
		std::function<void()> createState;
		std::function<void(bool)> waitForSave;
	};

	GuiControlCenter(Window* window, const std::string& game, const EsPanelOptions& options, int volume, const std::vector<ControlCenterSaveState>& saveStates, const Actions& actions);
	~GuiControlCenter() override = default;

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void onSizeChanged() override;
	void render(const Transform4x4f& parentTrans) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

	// After a state is deleted, the runtime rebuilds the list and hands it back here.
	void setSaveStates(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable);

	// The runtime waited for the emulator's own save hotkey; show the refreshed list.
	void finishSaveState(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable);

	bool isAwaitingSave() const
	{
		return mPanel.isWaiting;
	}

	void close()
	{
		mClosed = true;
	}
	bool isClosed() const
	{
		return mClosed;
	}

  private:
	using Text = std::shared_ptr<TextComponent>;
	using Image = std::shared_ptr<ImageComponent>;

	struct MainRow
	{
		Text label;
		Text value;         // on the right, or null
		float labelShare;   // of the width
		unsigned int valueColor;
	};
	struct SaveRow
	{
		Text text;
		Image thumbnail;
	};
	struct Shortcut
	{
		Text label;
		std::vector<Image> buttons;
	};
	struct Memory
	{
		Text label;
		Text value;
		EsMemory usage = {};
	};

	void addRows();
	void addShortcuts();
	void addMemory(Memory& memory, const std::string& label);

	void act(const EsPanelAnswer& answer);
	void readMemory();

	void refresh();
	void refreshLayout();
	void refreshHeader();
	void refreshMainRow(EsPanelRow row);
	void refreshSaveRow(int seen);
	void refreshShortcut(int index);
	void refreshMemory(const Memory& memory, float y);

	EsPanel mPanel;
	EsPanelLayout mLayout = {};
	Actions mActions;
	std::vector<ControlCenterSaveState> mSaveStates;

	Text mTitle;
	Text mGame;
	Text mHint;
	Text mEmptyStates;
	std::array<MainRow, 5> mMainRows;   // by EsPanelRow
	std::array<SaveRow, ES_PANEL_SEEN_SAVES> mSaveRows;
	std::vector<Shortcut> mShortcuts;
	Memory mRam;
	Memory mVram;

	int mStatsElapsed = 0;
	bool mHotkeyDown = false;
	bool mClosed = false;
};
