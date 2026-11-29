#pragma once

#include "ControlCenterSaveState.h"
#include "GuiComponent.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class ImageComponent;
class TextComponent;

// The card shown over a running game by ControlCenter: volume, save states, quit and resume.
class GuiControlCenter : public GuiComponent
{
  public:
	GuiControlCenter(Window* window, const std::string& game, const std::string& artwork, int volume, bool volumeAvailable,
	    const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable, bool saveStatesCreatable,
	    const std::function<void(int)>& onVolume, const std::function<void()>& onQuit,
	    const std::function<void(int)>& onLoadState, const std::function<void(int)>& onDeleteState,
	    const std::function<void()>& onCreateState);
	~GuiControlCenter() override = default;

	bool input(InputConfig* config, Input input) override;
	void onSizeChanged() override;
	void render(const Transform4x4f& parentTrans) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

	// After a state is deleted, the runtime rebuilds the list and hands it back here.
	void setSaveStates(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable);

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
		Quit,
		Resume
	};

	enum class Page
	{
		Main,
		SaveStates
	};

	static constexpr int VisibleSaveRows = 6;

	int mainRowCount() const
	{
		return static_cast<int>(mMainRows.size());
	}
	int saveItemCount() const
	{
		return static_cast<int>(mSaveStates.size()) + (mSaveStatesCreatable ? 1 : 0);
	}
	Row mainRowAt(int index) const
	{
		return mMainRows[index];
	}
	int visibleSaveRows() const;
	void moveMain(int delta);
	void moveSave(int delta);
	void adjust(int delta);
	void activate();
	void openSavePage();
	void backToMain();
	void loadSelectedState();
	void relayout();
	void refresh();
	void refreshSaveRows();

	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mGame;
	std::shared_ptr<TextComponent> mVolumeLabel;
	std::shared_ptr<TextComponent> mVolumeValue;
	std::shared_ptr<TextComponent> mSaveStatesLabel;
	std::shared_ptr<TextComponent> mQuit;
	std::shared_ptr<TextComponent> mResume;
	std::shared_ptr<TextComponent> mHint;
	std::shared_ptr<TextComponent> mEmptyStates;
	std::shared_ptr<ImageComponent> mPreview;
	std::vector<std::shared_ptr<TextComponent>> mSaveRows;

	std::vector<ControlCenterSaveState> mSaveStates;
	std::vector<Row> mMainRows;
	std::string mArtwork;

	std::function<void(int)> mOnVolume;
	std::function<void()> mOnQuit;
	std::function<void(int)> mOnLoadState;
	std::function<void(int)> mOnDeleteState;
	std::function<void()> mOnCreateState;

	int mVolume;
	int mRestoreVolume = 50;
	bool mVolumeAvailable;
	bool mSaveStatesAvailable;
	bool mSaveStatesCreatable;
	bool mClosed = false;

	Page mPage = Page::Main;
	int mMainSelected = 0;
	int mSaveSelected = 0;
	int mSaveOffset = 0;

	float mCardX = 0;
	float mCardY = 0;
	float mCardW = 0;
	float mCardH = 0;
	float mRowsY = 0;
	float mRowH = 0;
	float mPad = 0;
	float mPreviewX = 0;
	float mPreviewY = 0;
	float mPreviewW = 0;
	float mPreviewH = 0;

	unsigned int mTextColor = 0xFFFFFFFF;
	unsigned int mDimColor = 0x999999FF;
	unsigned int mSelectedColor = 0xFFFFFFFF;
	unsigned int mSelectorColor = 0xFFFFFF30;
};
