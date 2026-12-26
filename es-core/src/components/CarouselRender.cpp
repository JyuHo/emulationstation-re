// Carousel rendering.
//
// renderCarousel() lays the logos out along the configured axis, applies the
// scale/rotation/opacity of each position and draws the default background
// gradient behind them. The selected entry is drawn last so it always sits on
// top of its neighbours.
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

void CarouselComponent::render(const Transform4x4f& parentTrans)
{
	if (size() == 0 || !mVisible)
		return;   // nothing to render

	Transform4x4f trans = getTransform() * parentTrans;

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	Renderer::pushClipRect(rect);
	renderCarousel(trans);
	Renderer::popClipRect();

	if (!mWasRendered && mShowing)
	{
		mWasRendered = true;
		onShow();
	}
}

void CarouselComponent::renderCarousel(const Transform4x4f& trans)
{
	Transform4x4f carouselTrans = trans;

	Renderer::setMatrix(carouselTrans);

	if (mColor != 0 || mColorEnd != 0)
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), mColor, mColorEnd, mColorGradientHorizontal);

	const bool isVertical = mType == CarouselType::VERTICAL || mType == CarouselType::VERTICAL_WHEEL;
	EsCarouselSide side = EsCarouselSide::Center;
	if (mLogoAlignment == (isVertical ? ALIGN_LEFT : ALIGN_TOP))
		side = EsCarouselSide::Start;
	else if (mLogoAlignment == (isVertical ? ALIGN_RIGHT : ALIGN_BOTTOM))
		side = EsCarouselSide::End;

	const EsCarousel carousel = {
		{ mSize.x(), mSize.y() }, { mLogoSize.x(), mLogoSize.y() }, { mLogoPos.x(), mLogoPos.y() },
		mCamOffset, mLogoScale, mScaledSpacing, mLogoRotation, mMinLogoOpacity,
		mMaxLogoCount, mCursor, static_cast<int32_t>(mEntries.size()), static_cast<uint8_t>(mType), side
	};
	std::vector<EsCarouselLogo> logos;
	es_carousel_logos(&carousel, getLogoRange(), &logos, [](void* out, const EsCarouselLogo* logo)
	    { static_cast<std::vector<EsCarouselLogo>*>(out)->push_back(*logo); });

	for (const EsCarouselLogo& logo : logos)
	{
		ensureLogo(mEntries.at(logo.item));

		const std::shared_ptr<GuiComponent>& comp = mEntries.at(logo.item).data.logo;
		if (mType == CarouselType::VERTICAL_WHEEL || mType == CarouselType::HORIZONTAL_WHEEL)
		{
			comp->setRotationDegrees(logo.rotation);
			comp->setRotationOrigin(mLogoRotationOrigin);
		}

		if (!mAnyLogoHasOpacityStoryboard)
			comp->setOpacity(logo.opacity);

		if (!mAnyLogoHasScaleStoryboard)
			comp->setScale(logo.scale);

		Transform4x4f logoTrans = carouselTrans;
		logoTrans.translate(Vector3f(logo.x, logo.y, 0));
		comp->render(logoTrans);
	}
}
