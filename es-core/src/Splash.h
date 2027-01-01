#pragma once

#include <string>
#include "components/ImageComponent.h"
#include "components/TextComponent.h"

class Window;
class TextureResource;
class ThemeData;

#define DEFAULT_SPLASH_IMAGE ":/logo.png"
#define OLD_SPLASH_LAYOUT false

class Splash
{
  public:
	// Splash screen owned by Window. It draws the themed background, label and
	// progress bar while the frontend starts, and can bind the game splash to the
	// current game. Construction is split into setupProgressBar() and
	// setupBindings(); rendering lives in SplashRender.cpp.
	Splash(Window* window, const std::string image, bool fullScreenBackGround = true, IBindable* bindable = nullptr);
	~Splash();

	void update(const std::string& text, float percent = -1);
	void render(float opacity, bool swapBuffers = true);

  private:
	void setupProgressBar(const std::shared_ptr<ThemeData>& theme, bool useOldSplashLayout);
	void setupBindings(const std::shared_ptr<ThemeData>& theme, Window* window, IBindable* bindable, bool fullScreenBackGround);
	void sortExtras();

	ImageComponent mBackground;
	TextComponent mText;
	float mPercent;

	ImageComponent mInactiveProgressbar;
	ImageComponent mActiveProgressbar;

	unsigned int mBackgroundColor;
	float mRoundCorners;

	std::shared_ptr<TextureResource> mTexture;

	std::vector<GuiComponent*> mExtras;
};
