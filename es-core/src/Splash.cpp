#include "Splash.h"
#include "ThemeData.h"
#include "Window.h"
#include "es_rust_splash.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "components/NinePatchComponent.h"
#include "utils/RustText.h"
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
	const EsSplashDefaults defaults = es_splash_defaults();
	mBackgroundColor = defaults.backgroundColor;
	mRoundCorners = defaults.roundCorners;
	mPercent = defaults.percent;

	// Theme
	auto theme = std::make_shared<ThemeData>();

	std::string themeResourceName;
	es_splash_theme_resource_name(fullScreenBackGround, &themeResourceName, Utils::RustText::append);
	std::string themeFilePath = ResourceManager::getInstance()->getResourcePath(themeResourceName);

	bool themeSetFound = false;
	std::string themeSetFile;
	bool themeSetFileExists = false;
	std::map<std::string, ThemeSet> themeSets = ThemeData::getThemeSets();
	auto themeset = themeSets.find(Settings::getInstance()->getString("ThemeSet"));
	if (themeset != themeSets.cend())
	{
		themeSetFound = true;
		es_splash_theme_set_file(fullScreenBackGround, Utils::RustText::view(themeset->second.path), &themeSetFile, Utils::RustText::append);
		themeSetFileExists = Utils::FileSystem::exists(themeSetFile);
	}

	const bool defaultThemeFileExists = Utils::FileSystem::exists(themeFilePath);
	const EsSplashThemeChoice themeChoice = es_splash_theme_choice(themeSetFound, themeSetFileExists, defaultThemeFileExists, OLD_SPLASH_LAYOUT);
	if (themeChoice.useThemeSetFile)
		themeFilePath = themeSetFile;
	const bool useOldSplashLayout = themeChoice.oldLayout;

	if (themeChoice.loadTheme)
	{
		std::map<std::string, std::string> sysData;

		try
		{
			theme->loadFile("splash", sysData, themeFilePath);
		}
		catch (...)
		{
		}
	}

	// Background image
	std::string imagePath = image;

	auto backGroundImageTheme = theme->getElement("splash", "background", "image");
	const bool hasThemeBackgroundPath = backGroundImageTheme && backGroundImageTheme->has("path");
	std::string themeBackgroundPath = hasThemeBackgroundPath ? backGroundImageTheme->get<std::string>("path") : std::string();
	const bool themeBackgroundFileExists = hasThemeBackgroundPath && ResourceManager::getInstance()->fileExists(themeBackgroundPath);
	if (es_splash_theme_background_path(hasThemeBackgroundPath, Utils::RustText::view(themeBackgroundPath), themeBackgroundFileExists))
		imagePath = themeBackgroundPath;

	const bool hasLinearSmooth = backGroundImageTheme && backGroundImageTheme->has("linearSmooth");
	const bool linearSmoothSetting = hasLinearSmooth && backGroundImageTheme->get<bool>("linearSmooth");
	const EsSplashLayout layout = es_splash_layout(fullScreenBackGround, useOldSplashLayout, backGroundImageTheme != nullptr, hasLinearSmooth, linearSmoothSetting, Renderer::getScreenWidth(), Renderer::getScreenHeight());

	mBackground.setOrigin(layout.originX, layout.originY);
	mBackground.setPosition(layout.positionX, layout.positionY);
	if (layout.hasMaxSize)
		mBackground.setMaxSize(layout.maxWidth, layout.maxHeight);
	if (layout.hasMinSize)
		mBackground.setMinSize(layout.minWidth, layout.minHeight);
	if (layout.hasRoundCorners)
		mBackground.setRoundCorners(layout.roundCorners);

	// Label
	auto font = Font::get(FONT_SIZE_MEDIUM);

	const bool hasThemeLabel = theme->getElement("splash", "label", "text") != nullptr;
	const EsSplashLabel label = es_splash_label(useOldSplashLayout, fullScreenBackGround, hasThemeLabel, Renderer::getScreenWidth(), Renderer::getScreenHeight());
	mText.setColor(label.color);
	mText.setHorizontalAlignment(ALIGN_CENTER);
	mText.setFont(font);
	mText.setPosition(label.positionX, label.positionY);
	mText.setSize(label.width, font->getLetterHeight());

	if (layout.applyTheme)
		mBackground.applyTheme(theme, "splash", "background", ThemeFlags::ALL ^ (ThemeFlags::PATH));

	if (ResourceManager::getInstance()->fileExists(imagePath))
	{
		auto maxSize = mBackground.getMaxSizeInfo();
		mTexture = TextureResource::get(imagePath, false, layout.linearSmooth, true, false, false, &maxSize);
		mBackground.setImage(mTexture);

		if (es_splash_keeps_resources(fullScreenBackGround))
			mTexture->keepOnce();
	}

	if (label.applyTheme)
		mText.applyTheme(theme, "splash", "label", ThemeFlags::ALL ^ (ThemeFlags::TEXT));
	else if (label.applyGlow)
	{
		mText.setGlowColor(label.glowColor);
		mText.setGlowSize(label.glowSize);
		mText.setGlowOffset(label.glowOffsetX, label.glowOffsetY);
	}

	// Splash background
	auto elem = theme->getElement("splash", "splash", "splash");
	const bool hasBackgroundColor = elem && elem->has("backgroundColor");
	const unsigned int themeBackgroundColor = hasBackgroundColor ? elem->get<unsigned int>("backgroundColor") : 0;
	mBackgroundColor = es_splash_background_color(hasBackgroundColor, themeBackgroundColor);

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

void Splash::sortExtras()
{
	const size_t count = mExtras.size();
	std::vector<float> zIndexes(count);
	for (size_t i = 0; i < count; i++)
		zIndexes[i] = mExtras[i]->getZIndex();
	std::vector<size_t> order(count);
	es_splash_sort_extras(zIndexes.data(), count, order.data());
	std::vector<GuiComponent*> sorted(count);
	for (size_t i = 0; i < count; i++)
		sorted[i] = mExtras[order[i]];
	mExtras.swap(sorted);
}
