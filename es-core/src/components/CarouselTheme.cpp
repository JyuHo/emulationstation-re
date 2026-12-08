#include "CarouselComponent.h"
#include "Settings.h"
#include "Log.h"
#include "animations/LambdaAnimation.h"
#include "Sound.h"
#include "LocaleES.h"
#include "InputManager.h"
#include "Window.h"
#include "Log.h"
#include "BindingManager.h"

// buffer values for scrolling velocity (left, stopped, right)
const int logoBuffersLeft[] = { -5, -2, -1 };
const int logoBuffersRight[] = { 1, 2, 5 };

void CarouselComponent::getCarouselFromTheme(const ThemeData::ThemeElement* elem)
{
	Vector2f size = mThemeViewName == "gamecarousel" ? mSize : Vector2f(Renderer::getScreenWidth(), Renderer::getScreenHeight());

	if (elem->has("type"))
	{
		if (!(elem->get<std::string>("type").compare("vertical")))
			mType = CarouselType::VERTICAL;
		else if (!(elem->get<std::string>("type").compare("vertical_wheel")))
			mType = CarouselType::VERTICAL_WHEEL;
		else if (!(elem->get<std::string>("type").compare("horizontal_wheel")))
			mType = CarouselType::HORIZONTAL_WHEEL;
		else
			mType = CarouselType::HORIZONTAL;
	}
	if (elem->has("logoScale"))
		mLogoScale = elem->get<float>("logoScale");
	if (elem->has("logoSize"))
		mLogoSize = elem->get<Vector2f>("logoSize") * size;
	if (elem->has("logoPos"))
		mLogoPos = elem->get<Vector2f>("logoPos") * size;
	if (elem->has("maxLogoCount"))
		mMaxLogoCount = (int)Math::round(elem->get<float>("maxLogoCount"));
	if (elem->has("logoRotation"))
		mLogoRotation = elem->get<float>("logoRotation");
	if (elem->has("logoRotationOrigin"))
		mLogoRotationOrigin = elem->get<Vector2f>("logoRotationOrigin");
	if (elem->has("logoAlignment"))
	{
		if (!(elem->get<std::string>("logoAlignment").compare("left")))
			mLogoAlignment = ALIGN_LEFT;
		else if (!(elem->get<std::string>("logoAlignment").compare("right")))
			mLogoAlignment = ALIGN_RIGHT;
		else if (!(elem->get<std::string>("logoAlignment").compare("top")))
			mLogoAlignment = ALIGN_TOP;
		else if (!(elem->get<std::string>("logoAlignment").compare("bottom")))
			mLogoAlignment = ALIGN_BOTTOM;
		else
			mLogoAlignment = ALIGN_CENTER;
	}

	if (elem->has("color"))
		mColor = mColorEnd = elem->get<unsigned int>("color");
	if (elem->has("colorEnd"))
		mColorEnd = elem->get<unsigned int>("colorEnd");
	if (elem->has("gradientType"))
		mColorGradientHorizontal = elem->get<std::string>("gradientType").compare("horizontal");

	if (elem->has("scrollSound"))
		mScrollSound = elem->get<std::string>("scrollSound");

	if (elem->has("defaultTransition"))
		mDefaultTransition = elem->get<std::string>("defaultTransition");

	if (elem->has("transitionSpeed"))
		mTransitionSpeed = elem->get<float>("transitionSpeed");

	if (elem->has("minLogoOpacity"))
		mMinLogoOpacity = elem->get<float>("minLogoOpacity");

	if (elem->has("scaledLogoSpacing"))
		mScaledSpacing = elem->get<float>("scaledLogoSpacing");

	if (elem->has("imageSource"))
	{
		auto direction = elem->get<std::string>("imageSource");
		if (direction == "text")
			mImageSource = CarouselImageSource::TEXT;
		else if (direction == "image")
			mImageSource = CarouselImageSource::IMAGE;
		else if (direction == "marquee")
			mImageSource = CarouselImageSource::MARQUEE;
		else if (direction == "fanart")
			mImageSource = CarouselImageSource::FANART;
		else if (direction == "titleshot")
			mImageSource = CarouselImageSource::TITLESHOT;
		else if (direction == "boxart")
			mImageSource = CarouselImageSource::BOXART;
		else if (direction == "cartridge")
			mImageSource = CarouselImageSource::CARTRIDGE;
		else if (direction == "boxback")
			mImageSource = CarouselImageSource::BOXBACK;
		else if (direction == "mix")
			mImageSource = CarouselImageSource::MIX;
		else
			mImageSource = CarouselImageSource::THUMBNAIL;
	}
}

void CarouselComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	mTheme = theme;
	mThemeViewName = view;

	IList<CarouselComponentData, IBindable*>::applyTheme(theme, view, element, properties);

	const ThemeData::ThemeElement* carouselElem = theme->getElement(view, element, getThemeTypeName());
	if (carouselElem)
		getCarouselFromTheme(carouselElem);
}
