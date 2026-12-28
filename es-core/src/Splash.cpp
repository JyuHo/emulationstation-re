#include "Splash.h"
#include "ThemeData.h"
#include "Window.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "components/NinePatchComponent.h"
#include <algorithm>
#include <SDL3/SDL_events.h>
#include "BindingManager.h"

// Splash screen. The constructor builds the themed background, label and
// progress bar in one pass because the theme can change the layout between the
// old and new splash formats; the heavier sub-parts live in SplashProgress.cpp
// and SplashBindings.cpp. Rendering is in SplashRender.cpp so this file only
// owns construction, update() and teardown.
// NOLINTNEXTLINE
Splash::Splash(Window* window, const std::string image, bool fullScreenBackGround, IBindable* bindable)
    : mBackground(window),
      mText(window),
      mInactiveProgressbar(window),
      mActiveProgressbar(window)
{
	mBackgroundColor = 0x000000FF;
	mRoundCorners = 0.01;
	mPercent = -1;

	bool useOldSplashLayout = OLD_SPLASH_LAYOUT;

	// Theme
	auto theme = std::make_shared<ThemeData>();

	std::string themeFilePath = fullScreenBackGround ? ":/splash.xml" : ":/gamesplash.xml";
	themeFilePath = ResourceManager::getInstance()->getResourcePath(themeFilePath);

	std::map<std::string, ThemeSet> themeSets = ThemeData::getThemeSets();
	auto themeset = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
	if (themeset != themeSets.cend())
	{
		std::string path = themeset->second.path + (fullScreenBackGround ? "/splash.xml" : "/gamesplash.xml");
		if (Utils::FileSystem::exists(path))
			themeFilePath = path;
	}

	if (Utils::FileSystem::exists(themeFilePath))
	{
		std::map<std::string, std::string> sysData;

		try
		{
			theme->loadFile("splash", sysData, themeFilePath);
		}
		catch (...)
		{
		}

		useOldSplashLayout = false;
	}

	// Background image
	std::string imagePath = image;

	auto backGroundImageTheme = theme->getElement("splash", "background", "image");
	if (backGroundImageTheme && backGroundImageTheme->has("path"))
	{
		std::string tmp = backGroundImageTheme->get<std::string>("path");
		if (ResourceManager::getInstance()->fileExists(backGroundImageTheme->get<std::string>("path")) || tmp.find("{game:") != std::string::npos || tmp.find("{system:") != std::string::npos || tmp.find("{binding:") != std::string::npos)
			imagePath = tmp;
	}

	bool linearSmooth = false;
	if (backGroundImageTheme && backGroundImageTheme->has("linearSmooth"))
		linearSmooth = backGroundImageTheme->get<bool>("linearSmooth");

	if (fullScreenBackGround && !useOldSplashLayout)
	{
		mBackground.setOrigin(0.5, 0.5);
		mBackground.setPosition(Renderer::getScreenWidth() / 2, Renderer::getScreenHeight() / 2);

		if (backGroundImageTheme)
			mBackground.setMaxSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
		else
		{
			mBackground.setMinSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
			linearSmooth = true;
		}
	}
	else
	{
		mBackground.setOrigin(0.5, 0.5);
		mBackground.setPosition(Renderer::getScreenWidth() * 0.5f, Renderer::getScreenHeight() * 0.42f);

		if (useOldSplashLayout)
		{
			mBackground.setMaxSize(Renderer::getScreenWidth() * 0.80f, Renderer::getScreenHeight() * 0.60f);
			mBackground.setRoundCorners(0.02);
		}
		else
		{
			mBackground.setMaxSize(Renderer::getScreenWidth() * 0.71f, Renderer::getScreenHeight() * 0.55f);
			mBackground.setRoundCorners(0.02);
		}
	}

	// Label
	auto font = Font::get(FONT_SIZE_MEDIUM);

	if (useOldSplashLayout)
		mText.setColor(0xFFFFFFD0);
	else
		mText.setColor(0xFFFFFFFF);

	mText.setHorizontalAlignment(ALIGN_CENTER);
	mText.setFont(font);

	if (fullScreenBackGround)
		mText.setPosition(0, Renderer::getScreenHeight() * 0.78f);
	else
		mText.setPosition(0, Renderer::getScreenHeight() * 0.835f);

	mText.setSize(Renderer::getScreenWidth(), font->getLetterHeight());

	Vector2f mProgressPosition;
	Vector2f mProgressSize;

	if (backGroundImageTheme)
		mBackground.applyTheme(theme, "splash", "background", ThemeFlags::ALL ^ (ThemeFlags::PATH));

	if (ResourceManager::getInstance()->fileExists(imagePath))
	{
		auto maxSize = mBackground.getMaxSizeInfo();
		mTexture = TextureResource::get(imagePath, false, linearSmooth, true, false, false, &maxSize);
		mBackground.setImage(mTexture);

		if (!fullScreenBackGround)
			mTexture->keepOnce();
	}

	if (theme->getElement("splash", "label", "text"))
		mText.applyTheme(theme, "splash", "label", ThemeFlags::ALL ^ (ThemeFlags::TEXT));
	else if (fullScreenBackGround)
	{
		mText.setGlowColor(0x00000020);
		mText.setGlowSize(2);
		mText.setGlowOffset(1, 1);
	}

	// Splash background
	auto elem = theme->getElement("splash", "splash", "splash");
	if (elem && elem->has("backgroundColor"))
		mBackgroundColor = elem->get<unsigned int>("backgroundColor");

	// Progressbar
	setupProgressBar(theme, useOldSplashLayout);

	// Extras and bindings
	setupBindings(theme, window, bindable, fullScreenBackGround);

	// Don't waste time in waiting for vsync
	SDL_GL_SetSwapInterval(0);
}

Splash::~Splash()
{
	Renderer::setSwapInterval();

	for (auto extra : mExtras)
		delete extra;

	mExtras.clear();
}

void Splash::update(const std::string& text, float percent)
{
	mText.setText(text);
	mPercent = percent;
}
