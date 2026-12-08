#pragma once

#include "ControlCenterSaveState.h"
#include "GuiComponent.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class ImageComponent;
class TextComponent;

// The side panel shown over a running game by ControlCenter: volume, save states, quit and
// resume. It is drawn on the transparent ES window, so the game stays visible behind it.
class GuiControlCenter : public GuiComponent
{
  public:
	GuiControlCenter(Window* window, const std::string& game, int volume, bool volumeAvailable,
	    const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable, bool saveStatesCreatable,
	    bool saveStatesViaHotkey, const std::function<void(int)>& onVolume, const std::function<void()>& onQuit,
	    const std::function<void(int)>& onLoadState, const std::function<void(int)>& onDeleteState,
	    const std::function<void()>& onCreateState, const std::function<void(bool)>& onAwaitSave);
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
		return mAwaitingSave;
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
	enum class Row
	{
		Volume,
		SaveStates,
		Shortcuts,
		Quit,
		Resume
	};

	enum class Page
	{
		Main,
		SaveStates,
		Shortcuts
	};

	struct Shortcut
	{
		std::string label;
		std::vector<std::string> icons;
	};

	static constexpr int VisibleSaveRows = 6;

	int mainRowCount() const
	{
		return static_cast<int>(mMainRows.size());
	}
	bool canCreateState() const
	{
		return mSaveStatesCreatable || mSaveStatesViaHotkey;
	}
	int saveItemCount() const
	{
		return static_cast<int>(mSaveStates.size()) + (canCreateState() ? 1 : 0);
	}
	Row mainRowAt(int index) const
	{
		return mMainRows[index];
	}
	int visibleSaveRows() const;
	int hintLineCount() const;
	int shortcutCount() const
	{
		return static_cast<int>(mShortcuts.size());
	}
	void moveMain(int delta);
	void moveSave(int delta);
	void moveShortcuts(int delta);
	void adjust(int delta);
	void activate();
	void openSavePage();
	void openShortcutsPage();
	void backToMain();
	void loadSelectedState();
	void cancelAwaitingSave();
	void relayout();
	void refresh();
	void refreshSaveRows();
	void refreshStats();

	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mGame;
	std::shared_ptr<TextComponent> mVolumeLabel;
	std::shared_ptr<TextComponent> mVolumeValue;
	std::shared_ptr<TextComponent> mSaveStatesLabel;
	std::shared_ptr<TextComponent> mSaveStatesCount;
	std::shared_ptr<TextComponent> mShortcutsLabel;
	std::shared_ptr<TextComponent> mRamLabel;
	std::shared_ptr<TextComponent> mRamValue;
	std::shared_ptr<TextComponent> mVramLabel;
	std::shared_ptr<TextComponent> mVramValue;
	std::shared_ptr<TextComponent> mQuit;
	std::shared_ptr<TextComponent> mResume;
	std::shared_ptr<TextComponent> mHint;
	std::shared_ptr<TextComponent> mEmptyStates;
	std::vector<std::shared_ptr<TextComponent>> mSaveRows;
	std::vector<std::shared_ptr<ImageComponent>> mSaveThumbs;

	std::vector<Shortcut> mShortcuts;
	std::vector<std::shared_ptr<TextComponent>> mShortcutLabels;
	std::vector<std::vector<std::shared_ptr<ImageComponent>>> mShortcutIcons;

	std::vector<ControlCenterSaveState> mSaveStates;
	std::vector<Row> mMainRows;

	std::function<void(int)> mOnVolume;
	std::function<void()> mOnQuit;
	std::function<void(int)> mOnLoadState;
	std::function<void(int)> mOnDeleteState;
	std::function<void()> mOnCreateState;
	std::function<void(bool)> mOnAwaitSave;

	int mVolume;
	int mRestoreVolume = 50;
	bool mVolumeAvailable;
	bool mSaveStatesAvailable;
	bool mSaveStatesCreatable;
	bool mSaveStatesViaHotkey;
	bool mAwaitingSave = false;
	bool mHotkeyDown = false;
	bool mClosed = false;
	bool mConfirmDelete = false;

	Page mPage = Page::Main;
	int mMainSelected = 0;
	int mSaveSelected = 0;
	int mSaveOffset = 0;
	int mShortcutOffset = 0;
	int mVisibleShortcutRows = 0;
	int mStatsElapsed = 0;
	int mRamPercent = 0;
	int mVramPercent = 0;
	bool mRamAvailable = false;
	bool mVramAvailable = false;

	float mPanelX = 0;
	float mPanelY = 0;
	float mPanelW = 0;
	float mPanelH = 0;
	float mPad = 0;
	float mHeaderH = 0;
	float mRowsY = 0;
	float mRowH = 0;
	float mFooterH = 0;
	float mThumbW = 0;
	float mThumbH = 0;
	float mShortcutRowH = 0;
	float mShortcutIconH = 0;
	float mStatH = 0;
	float mStatsTop = 0;
	float mRamBarY = 0;
	float mVramBarY = 0;
	float mStatBarW = 0;

	unsigned int mTextColor = 0xFFFFFFFF;
	unsigned int mDimColor = 0x999999FF;
	unsigned int mTitleColor = 0xFFFFFFFF;
	unsigned int mHintColor = 0xFFFFFFB0;
	unsigned int mWarningColor = 0xFF5A5AFF;
	unsigned int mSelectedColor = 0xFFFFFFFF;
	unsigned int mSelectorColor = 0xFFFFFF30;
};
