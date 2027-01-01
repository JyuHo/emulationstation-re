#pragma once
#ifndef ES_CORE_WINDOW_H
#define ES_CORE_WINDOW_H

#include "HelpPrompt.h"
#include "InputConfig.h"
#include "PostedFunctions.h"
#include "Settings.h"
#include "es_rust_main_window.h"
#include "math/Vector2f.h"
#include "math/Vector2i.h"
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class FileData;
class Font;
class GuiComponent;
class HelpComponent;
class ImageComponent;
class InputConfig;
class TextCache;
class Transform4x4f;
struct HelpStyle;
class TextureResource;
class GuiInfoPopup;
class AsyncNotificationComponent;
class ThemeData;
class TextComponent;
class ControllerActivityComponent;
class VolumeInfoComponent;
class BatteryIndicatorComponent;
class Splash;
class IBindable;
struct EsWindowNotificationAction;
struct EsWindowNotifications;

// Main application window.
//
// Window owns the GUI stack, the help bar, notifications, the splash screen
// and the screen saver. It also funnels platform events (input, mouse, power,
// storage and theme changes) to the active components. The implementation is
// split into companion Window*.cpp files by responsibility.
class Window
{
  public:
	class ScreenSaver
	{
	  public:
		virtual void startScreenSaver() = 0;
		virtual void stopScreenSaver() = 0;
		virtual void nextVideo() = 0;
		virtual void renderScreenSaver() = 0;
		virtual bool allowSleep() = 0;
		virtual void update(int deltaTime) = 0;
		virtual bool isScreenSaverActive() = 0;
		virtual FileData* getCurrentGame() = 0;
		virtual void launchGame() = 0;
		virtual void resetCounts() = 0;
	};

	Window();
	~Window();

	void pushGui(GuiComponent* gui);
	// The control center overlay draws only its own top GUI on a transparent window, so the
	// game behind it is visible instead of the ES menu.
	void setRenderOnlyTop(bool value)
	{
		mRenderOnlyTop = value;
	}
	void displayNotificationMessage(const std::string& message, int duration = -1);

	void requestScreenshot()
	{
		mScreenshotRequested = true;
	}
	bool isScreenshotRequested() const
	{
		return mScreenshotRequested;
	}
	void captureScreenshotIfRequested();
	// Same, in the top right corner instead of the top center
	void displayCornerNotificationMessage(const std::string& message, int duration = -1);
	void removeGui(GuiComponent* gui);
	GuiComponent* peekGui();
	inline int getGuiStackSize()
	{
		return (int)mGuiStack.size();
	}

	void textInput(const char* text);
	void input(InputConfig* config, Input input);
	bool keyboardShortcut(InputConfig* config, Input input);   // WindowShortcuts.cpp: true when consumed
	void update(int deltaTime);
	void render();

	bool init(bool initRenderer = true, bool initInputManager = true);
	void deinit(bool deinitRenderer = true);

	void normalizeNextUpdate();

	bool isSleeping();   // a function that is posted wakes it

	// Splash screen
	std::string getCustomSplashScreenImage();
	void setCustomSplashScreen(const std::string& imagePath, std::string customText, IBindable* bindable = nullptr);
	void renderSplashScreen(std::string text, float percent = -1, float opacity = 1);
	void renderSplashScreen(float opacity = 1, bool swapBuffers = true);
	void closeSplashScreen();

	void renderHelpPromptsEarly(const Transform4x4f& transform, unsigned char opacity = 255);   // used to render HelpPrompts before a fade
	void setHelpPrompts(const std::vector<HelpPrompt>& prompts, const HelpStyle& style);

	void setScreenSaver(ScreenSaver* screenSaver)
	{
		mScreenSaver = screenSaver;
	}

	void stopNotificationPopups();

	void startScreenSaver();
	bool cancelScreenSaver();
	bool isScreenSaverActive() const
	{
		return mScreenSaver != nullptr && mScreenSaver->isScreenSaverActive();
	}
	void renderScreenSaver();

	void postToUiThread(const std::function<void()>& func, void* data = nullptr);
	void unregisterPostedFunctions(void* data);
	void reactivateGui();

	void onThemeChanged(const std::shared_ptr<ThemeData>& theme);

	AsyncNotificationComponent* createAsyncNotificationComponent(bool actionLine = false);

	void setGunCalibrationState(bool isCalibrating);

	// Mouse management
	void processMouseMove(int x, int y, bool touchScreen);
	void processMouseWheel(int delta);
	bool processMouseButton(int button, bool down, int x, int y);
	void releaseMouseCapture()
	{
		mMouseCapture = nullptr;
	}
	void setMouseCapture(GuiComponent* mouseCapture)
	{
		mMouseCapture = mouseCapture;
	}
	bool hasMouseCapture(GuiComponent* mouseCapture)
	{
		return mMouseCapture == mouseCapture;
	}

	void processStorageRequest(const std::string& line);
	void setReloadGamelistsCallback(const std::function<void()>& func);

  private:
	std::vector<GuiComponent*> hitTest(int x, int y);

	std::vector<EsPage> pages() const;
	void renderPages();
	void renderBlur();
	void renderStatistics();
	void renderGunBorders();
	void renderGunAims();
	void updateStatistics(int deltaTime);
	void updateClock(int deltaTime);

	std::map<size_t, AsyncNotificationComponent*> mAsyncNotificationComponent;
	void updateAsyncNotifications(int deltaTime);
	void renderAsyncNotifications(const Transform4x4f& trans);

	PostedFunctions mPosted;
	std::atomic<bool> mHasPosted = false;

	std::map<size_t, GuiInfoPopup*> mNotificationPopups;
	void updateNotificationPopups(int deltaTime);
	void layoutNotificationPopups();

	void processNotificationMessages();
	void queueNotificationMessage(const std::string& message, int duration, bool corner);
	void processSongTitleNotifications();
	void applyNotificationAction(const EsWindowNotificationAction* action);

	HelpComponent* mHelp;
	ImageComponent* mBackgroundOverlay;
	ScreenSaver* mScreenSaver;
	bool mRenderScreenSaver;

	std::vector<GuiComponent*> mScreenExtras;
	std::vector<GuiComponent*> mGuiStack;

	EsWindowNotifications* mWindowNotifications;

	std::vector<std::shared_ptr<Font>> mDefaultFonts;
	std::shared_ptr<Splash> mSplash;

	EsFrames mFrames = { 0, 0, 10 };

	std::unique_ptr<TextCache> mFrameDataText;

	EsRest mRest = { 0, 0, false, false };
	std::shared_ptr<TextComponent> mClock;
	std::shared_ptr<ControllerActivityComponent> mControllerActivity;
	std::shared_ptr<VolumeInfoComponent> mVolumeInfo;
	std::shared_ptr<BatteryIndicatorComponent> mBatteryIndicator;

	bool mRenderedHelpPrompts;
	bool mRenderOnlyTop = false;
	bool mScreenshotRequested = false;

	std::shared_ptr<TextComponent> mCalibrationText;

	std::shared_ptr<TextureResource> mGunAimTexture;
	std::shared_ptr<TextureResource> mMouseCursorTexture;

	GuiComponent* mMouseCapture;
	Vector2i mLastMousePoint;
	int mLastShowCursor;

	void renderMenuBackgroundShader();
	void resetMenuBackgroundShader();
	unsigned int mMenuBackgroundShaderTextureCache;

	std::function<void()> mReloadGamelistsCallback;

	struct StorageDispatch
	{
		std::mutex mutex;
		bool alive = true;
	};
	std::shared_ptr<StorageDispatch> mStorageDispatch = std::make_shared<StorageDispatch>();
	std::vector<std::string> mStorageQueue;
	bool mStorageProcessing = false;
	bool mStorageNeedReload = false;
};

#endif   // ES_CORE_WINDOW_H
