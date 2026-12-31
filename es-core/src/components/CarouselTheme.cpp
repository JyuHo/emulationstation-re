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
#include "utils/RustText.h"

void CarouselComponent::getCarouselFromTheme(const ThemeData::ThemeElement* elem)
{
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	const float own[2] = { mSize.x(), mSize.y() };
	float themeSize[2];
	es_carousel_theme_size(Utils::RustText::view(mThemeViewName), own, screen, themeSize);
	Vector2f size(themeSize[0], themeSize[1]);

	if (elem->has("type"))
		mOptions->kind = es_carousel_kind(Utils::RustText::view(elem->get<std::string>("type")));
	if (elem->has("logoScale"))
		mOptions->scale = elem->get<float>("logoScale");
	if (elem->has("logoSize"))
	{
		const Vector2f logo = elem->get<Vector2f>("logoSize") * size;
		std::copy_n(&logo.x(), 2, mOptions->logo);
	}
	if (elem->has("logoPos"))
	{
		const Vector2f place = elem->get<Vector2f>("logoPos") * size;
		std::copy_n(&place.x(), 2, mOptions->place);
	}
	if (elem->has("maxLogoCount"))
		mOptions->shown = es_carousel_shown(elem->get<float>("maxLogoCount"));
	if (elem->has("logoRotation"))
		mOptions->rotation = elem->get<float>("logoRotation");
	if (elem->has("logoRotationOrigin"))
		mLogoRotationOrigin = elem->get<Vector2f>("logoRotationOrigin");
	if (elem->has("logoAlignment"))
		mLogoAlignment = static_cast<Alignment>(es_carousel_alignment(Utils::RustText::view(elem->get<std::string>("logoAlignment"))));

	if (elem->has("color"))
		mOptions->color = mOptions->colorEnd = elem->get<unsigned int>("color");
	if (elem->has("colorEnd"))
		mOptions->colorEnd = elem->get<unsigned int>("colorEnd");
	if (elem->has("gradientType"))
		mOptions->isHorizontal = es_carousel_gradient_horizontal(Utils::RustText::view(elem->get<std::string>("gradientType")));

	if (elem->has("scrollSound"))
		mScrollSound = elem->get<std::string>("scrollSound");

	if (elem->has("defaultTransition"))
		mDefaultTransition = elem->get<std::string>("defaultTransition");

	if (elem->has("transitionSpeed"))
		mTransitionSpeed = elem->get<float>("transitionSpeed");

	if (elem->has("minLogoOpacity"))
		mOptions->minOpacity = elem->get<float>("minLogoOpacity");

	if (elem->has("scaledLogoSpacing"))
		mOptions->scaledSpacing = elem->get<float>("scaledLogoSpacing");

	if (elem->has("imageSource"))
		mImageSource = static_cast<CarouselImageSource>(es_carousel_image_source(Utils::RustText::view(elem->get<std::string>("imageSource"))));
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
