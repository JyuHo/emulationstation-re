#pragma once
#ifndef ES_APP_SYSTEM_SCREEN_SAVER_H
#define ES_APP_SYSTEM_SCREEN_SAVER_H

#include "Window.h"
#include "GuiComponent.h"
#include "renderers/Renderer.h"

#include <memory>
#include <string>

class ImageComponent;
class Sound;
class VideoComponent;
class TextComponent;

struct EsSaver;
struct EsGameSaver;
struct EsSaverStart;

class GameScreenSaverBase : public GuiComponent
{
public:
	GameScreenSaverBase(Window* window);
	~GameScreenSaverBase() override;

	virtual void setGame(FileData* mCurrentGame);

	void render(const Transform4x4f& transform) override;
	void update(int deltaTime) override;

	void setOpacity(unsigned char opacity) override;

protected:
	ImageComponent*		mMarquee;
	TextComponent*		mLabelGame;
	TextComponent*		mLabelSystem;
	TextComponent*		mLabelDate;
	TextComponent*		mLabelTime;

	ImageComponent*		mDecoration;

	Renderer::Rect		mViewport;

	EsGameSaver* mState;
};

class ImageScreenSaver : public GameScreenSaverBase
{
public:
	ImageScreenSaver(Window* window);
	~ImageScreenSaver() override;

	void setImage(const std::string path);
	bool hasImage();

	void render(const Transform4x4f& transform) override;	

private:
	ImageComponent*		mImage;	
};

class SystemScreenSaver;

class VideoScreenSaver : public GameScreenSaverBase
{
public:
	VideoScreenSaver(Window* window, SystemScreenSaver* systemScreenSaver);
	~VideoScreenSaver() override;

	void setVideo(const std::string path);
	void render(const Transform4x4f& transform) override;
	void update(int deltaTime) override;

private:
	VideoComponent*		mVideo;
	SystemScreenSaver* mSystemScreenSaver;
};

// Screensaver implementation for main window
class SystemScreenSaver : public Window::ScreenSaver
{
public:
	SystemScreenSaver(Window* window);
	virtual ~SystemScreenSaver();

	void startScreenSaver() override;
	void stopScreenSaver() override;
	void nextVideo() override;
	void renderScreenSaver() override;
	bool allowSleep() override;
	void update(int deltaTime) override;
	bool isScreenSaverActive() override;
	int getNextUpdateTimeout();

	FileData* getCurrentGame() override;
	void launchGame() override;
	void resetCounts() override;

  private:
	void applyStart(const EsSaverStart& start, const std::string& path);
	void dropMedia(bool fadingFromImage);

	std::shared_ptr<VideoScreenSaver>		mVideoScreensaver;
	std::shared_ptr<ImageScreenSaver>		mFadingImageScreensaver;
	std::shared_ptr<ImageScreenSaver>		mImageScreensaver;

	Window*			mWindow;
	EsSaver* mState;
};

#endif // ES_APP_SYSTEM_SCREEN_SAVER_H
