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
#include "es_rust_carousel_component.h"

namespace
{
	const ThemeData::ThemeElement* themeElement(void* element)
	{
		return static_cast<const ThemeData::ThemeElement*>(element);
	}

	bool themeHas(void* element, EsText name)
	{
		return themeElement(element)->has(Utils::RustText::text(name));
	}

	float themeFloat(void* element, EsText name)
	{
		return themeElement(element)->get<float>(Utils::RustText::text(name));
	}

	uint32_t themeUint(void* element, EsText name)
	{
		return themeElement(element)->get<unsigned int>(Utils::RustText::text(name));
	}

	void themePair(void* element, EsText name, float out[2])
	{
		const Vector2f value = themeElement(element)->get<Vector2f>(Utils::RustText::text(name));
		out[0] = value.x();
		out[1] = value.y();
	}

	void themeText(void* element, EsText name, void* out, EsAppend append)
	{
		const std::string value = themeElement(element)->get<std::string>(Utils::RustText::text(name));
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}
}   // namespace

void CarouselComponent::getCarouselFromTheme(const ThemeData::ThemeElement* elem)
{
	EsCarouselThemeHost host = { const_cast<void*>(static_cast<const void*>(elem)), this, themeHas, themeFloat, themeUint, themePair, themeText,
		[](void* owner, EsCarouselThemeText field, EsText value)
		{
		    auto* self = static_cast<CarouselComponent*>(owner);
		    if (field == EsCarouselThemeText::ScrollSound)
			    self->mScrollSound = Utils::RustText::text(value);
		    else
			    self->mDefaultTransition = Utils::RustText::text(value);
		} };
	EsCarouselComponentThemeState state = { { mLogoRotationOrigin.x(), mLogoRotationOrigin.y() }, static_cast<uint8_t>(mLogoAlignment), mTransitionSpeed,
		static_cast<uint8_t>(mImageSource) };
	const float own[2] = { mSize.x(), mSize.y() };
	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	es_carousel_component_apply_theme(mOptions, Utils::RustText::view(mThemeViewName), own, screen, &host, &state);
	mLogoRotationOrigin.x() = state.rotationOrigin[0];
	mLogoRotationOrigin.y() = state.rotationOrigin[1];
	mLogoAlignment = static_cast<Alignment>(state.alignment);
	mTransitionSpeed = state.transitionSpeed;
	mImageSource = static_cast<CarouselImageSource>(state.imageSource);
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
