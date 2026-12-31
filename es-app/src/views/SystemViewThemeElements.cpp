// Theme element lookup for the system view.
//
// The helpers here resolve the carousel, info bar, background and navigation
// elements from the active theme, with the legacy element names kept as
// fallbacks for older themes.
#include "views/SystemView.h"

#include "animations/LambdaAnimation.h"
#include "guis/GuiMsgBox.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "SystemConf.h"
#include "guis/GuiMenu.h"
#include "AudioManager.h"
#include "Log.h"
#include "components/VideoComponent.h"
#include "components/VideoVlcComponent.h"
#include "guis/GuiNetPlay.h"
#include "SystemRandomPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "CollectionSystemManager.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"
#include "utils/RustText.h"
#include "es_rust_ui_final_views.h"

CarouselComponent* SystemView::newCarousel()
{
	auto carousel = new CarouselComponent(mWindow);
	carousel->setDefaultBackground(0xFFFFFFD8, 0xFFFFFFD8, true);
	carousel->setThemedContext("logo", "logoText", "systemcarousel", "carousel", CarouselType::HORIZONTAL, CarouselImageSource::IMAGE);
	carousel->setCursorChangedCallback([this](CursorState state)
	    { onCursorChanged(state); });
	return carousel;
}

void SystemView::getViewElements(const std::shared_ptr<ThemeData>& theme)
{
	LOG(LogDebug) << "SystemView::getViewElements()";

	const ThemeData::ThemeElement* textListElem = theme->getElement("system", "textlist", "textlist");
	const ThemeData::ThemeElement* imageGridElem = textListElem == nullptr ? theme->getElement("system", "imagegrid", "imagegrid") : nullptr;
	switch (es_final_system_layout(textListElem != nullptr, imageGridElem != nullptr))
	{
	case EsFinalSystemLayout::TextList:
		if (!mCarousel.isTextList())
		{
			auto textListNative = new TextListComponent<SystemData*>(mWindow);
			textListNative->setCursorChangedCallback([this](CursorState state)
			    { onCursorChanged(state); });
			mCarousel.attach(textListNative);
		}

		getDefaultElements();
		mCarousel.applyTheme(theme, "system", "textlist", ThemeFlags::ALL);
		break;
	case EsFinalSystemLayout::ImageGrid:
		if (!mCarousel.isGrid())
		{
			auto imageGridNative = new ImageGridComponent<SystemData*>(mWindow);
			imageGridNative->setThemeName("system");
			imageGridNative->setCursorChangedCallback([this](CursorState state)
			    { onCursorChanged(state); });
			mCarousel.attach(imageGridNative);
		}

		getDefaultElements();

		mCarousel.applyTheme(theme, "system", "imagegrid", ThemeFlags::ALL);
		break;
	case EsFinalSystemLayout::Carousel:
		if (!mCarousel.isCarousel())
			mCarousel.attach(newCarousel());

		getDefaultElements();

		mCarousel.applyTheme(theme, "system", "systemcarousel", ThemeFlags::ALL);

		const ThemeData::ThemeElement* carouselElem = theme->getElement("system", "systemcarousel", "carousel");
		if (carouselElem)
			getCarouselFromTheme(carouselElem);
		break;
	}

	// load <system name="system" extraTransition="" extraTransitionSpeed="" extraTransitionHorizontal=""> attributes overrides
	auto carousel = mCarousel.asCarousel();
	mExtraTransitionType = carousel ? carousel->getDefaultTransition() : "fade";
	mExtraTransitionSpeed = carousel ? carousel->getTransitionSpeed() : 350.0f;
	mExtraTransitionHorizontal = carousel ? carousel->isHorizontalCarousel() : false;

	auto view = theme->getView("system");
	EsFinalSystemTransition transition = {};
	std::string transitionKind;
	const std::string noView;
	if (view != nullptr)
		es_final_system_transition(Utils::RustText::view(mExtraTransitionType), mExtraTransitionSpeed, mExtraTransitionHorizontal, true,
		    Utils::RustText::view(view->extraTransition), view->extraTransitionSpeed, Utils::RustText::view(view->extraTransitionDirection),
		    &transition, &transitionKind, Utils::RustText::append);
	else
		es_final_system_transition(Utils::RustText::view(mExtraTransitionType), mExtraTransitionSpeed, mExtraTransitionHorizontal, false,
		    Utils::RustText::view(noView), -1.0f, Utils::RustText::view(noView), &transition, &transitionKind, Utils::RustText::append);

	mExtraTransitionType = transitionKind;
	mExtraTransitionSpeed = transition.speed;
	mExtraTransitionHorizontal = transition.horizontal;

	const ThemeData::ThemeElement* sysInfoElem = theme->getElement("system", "systemInfo", "text");
	if (sysInfoElem)
	{
		mSystemInfo.applyTheme(theme, "system", "systemInfo", ThemeFlags::ALL);
		mSystemInfo.setOpacity(0);
	}

	for (auto sb : mStaticBackgrounds)
		delete sb;
	mStaticBackgrounds.clear();

	for (const auto& name : theme->getElementNames("system", "image"))
	{
		if (es_final_is_static_background(Utils::RustText::view(name)))
		{
			ImageComponent* staticBackground = new ImageComponent(mWindow, false);
			staticBackground->applyTheme(theme, "system", name, ThemeFlags::ALL);
			mStaticBackgrounds.push_back(staticBackground);
		}
	}

	for (const auto& name : theme->getElementNames("system", "video"))
	{
		if (es_final_is_static_background(Utils::RustText::view(name)))
		{
			VideoVlcComponent* sv = new VideoVlcComponent(mWindow);
			sv->applyTheme(theme, "system", name, ThemeFlags::ALL);
			mStaticBackgrounds.push_back(sv);
		}
	}

	std::stable_sort(mStaticBackgrounds.begin(), mStaticBackgrounds.end(), [](GuiComponent* a, GuiComponent* b)
	    { return b->getZIndex() > a->getZIndex(); });

	mViewNeedsReload = false;
}

//  Render system carousel
void SystemView::getDefaultElements()
{
	// Transitions
	mExtraTransitionType = "";
	mExtraTransitionSpeed = 500.0f;
	mExtraTransitionHorizontal = true;

	// Carousel
	mCarousel.setZIndex(40);
	mCarousel.setDefaultZIndex(40);
	const float screen[] = { mSize.x(), mSize.y() };
	const EsFinalSystemLayoutMetrics metrics = es_final_system_layout_metrics(screen, mSystemInfo.getFont()->getLetterHeight());
	mCarousel.setSize(metrics.carouselWidth, metrics.carouselHeight);
	mCarousel.setPosition(metrics.carouselX, metrics.carouselY);

	auto carousel = mCarousel.asCarousel();
	if (carousel)
		carousel->setDefaultBackground(0xFFFFFFD8, 0xFFFFFFD8, true);

	// System Info Bar
	mSystemInfo.setSize(metrics.infoWidth, metrics.infoHeight);
	mSystemInfo.setPosition(metrics.infoX, metrics.infoY);
	mSystemInfo.setBackgroundColor(0xDDDDDDD8);
	mSystemInfo.setRenderBackground(true);
	mSystemInfo.setFont(Font::get((int)(0.035f * mSize.y()), Font::getDefaultPath()));
	mSystemInfo.setColor(0x000000FF);
	mSystemInfo.setZIndex(50);
	mSystemInfo.setDefaultZIndex(50);

	for (auto sb : mStaticBackgrounds)
		delete sb;

	mStaticBackgrounds.clear();
}

void SystemView::getCarouselFromTheme(const ThemeData::ThemeElement* elem)
{
	if (elem->has("systemInfoDelay"))
		mSystemInfoDelay = elem->get<float>("systemInfoDelay");

	if (elem->has("systemInfoCountOnly"))
		mSystemInfoCountOnly = elem->get<bool>("systemInfoCountOnly");
}
