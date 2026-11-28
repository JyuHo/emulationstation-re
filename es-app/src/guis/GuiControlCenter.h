#pragma once

#include "GuiComponent.h"

#include <functional>
#include <memory>
#include <string>

class TextComponent;

// The card shown over a running game by ControlCenter: volume, quit the game, resume.
class GuiControlCenter : public GuiComponent
{
  public:
	GuiControlCenter(Window* window, const std::string& game, int volume, bool volumeAvailable,
	    const std::function<void(int)>& onVolume, const std::function<void()>& onQuit);
	~GuiControlCenter() override = default;

	bool input(InputConfig* config, Input input) override;
	void onSizeChanged() override;
	void render(const Transform4x4f& parentTrans) override;
	std::vector<HelpPrompt> getHelpPrompts() override;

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
		Quit,
		Resume
	};

	int rowCount() const
	{
		return mVolumeAvailable ? 3 : 2;
	}
	Row rowAt(int index) const;
	void move(int delta);
	void adjust(int delta);
	void activate();
	void refresh();

	std::shared_ptr<TextComponent> mTitle;
	std::shared_ptr<TextComponent> mGame;
	std::shared_ptr<TextComponent> mVolumeLabel;
	std::shared_ptr<TextComponent> mVolumeValue;
	std::shared_ptr<TextComponent> mQuit;
	std::shared_ptr<TextComponent> mResume;
	std::shared_ptr<TextComponent> mHint;

	std::function<void(int)> mOnVolume;
	std::function<void()> mOnQuit;

	int mVolume;
	int mRestoreVolume = 50;
	bool mVolumeAvailable;
	bool mClosed = false;
	int mSelected = 0;

	float mCardX = 0;
	float mCardY = 0;
	float mCardW = 0;
	float mCardH = 0;
	float mRowsY = 0;
	float mRowH = 0;
	float mPad = 0;

	unsigned int mTextColor = 0xFFFFFFFF;
	unsigned int mDimColor = 0x999999FF;
	unsigned int mSelectedColor = 0xFFFFFFFF;
	unsigned int mSelectorColor = 0xFFFFFF30;
};
