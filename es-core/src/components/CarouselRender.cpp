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

// buffer values for scrolling velocity (left, stopped, right)
const int logoBuffersLeft[] = { -5, -2, -1 };
const int logoBuffersRight[] = { 1, 2, 5 };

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

	// draw logos
	Vector2f logoSpacing(0.0, 0.0);   // NB: logoSpacing will include the size of the logo itself as well!
	float xOff = 0.0;
	float yOff = 0.0;

	switch (mType)
	{
	case CarouselType::VERTICAL_WHEEL:
		yOff = (mSize.y() - mLogoSize.y()) / 2.f - (mCamOffset * logoSpacing[1]);
		if (mLogoAlignment == ALIGN_LEFT)
			xOff = mLogoSize.x() / 10.f;
		else if (mLogoAlignment == ALIGN_RIGHT)
			xOff = mSize.x() - (mLogoSize.x() * 1.1f);
		else
			xOff = (mSize.x() - mLogoSize.x()) / 2.f;
		break;
	case CarouselType::VERTICAL:
		logoSpacing[1] = ((mSize.y() - (mLogoSize.y() * mMaxLogoCount)) / (mMaxLogoCount)) + mLogoSize.y();
		yOff = (mSize.y() - mLogoSize.y()) / 2.f - (mCamOffset * logoSpacing[1]);

		if (mLogoAlignment == ALIGN_LEFT)
			xOff = mLogoSize.x() / 10.f;
		else if (mLogoAlignment == ALIGN_RIGHT)
			xOff = mSize.x() - (mLogoSize.x() * 1.1f);
		else
			xOff = (mSize.x() - mLogoSize.x()) / 2;
		break;
	case CarouselType::HORIZONTAL_WHEEL:
		xOff = (mSize.x() - mLogoSize.x()) / 2 - (mCamOffset * logoSpacing[1]);
		if (mLogoAlignment == ALIGN_TOP)
			yOff = mLogoSize.y() / 10;
		else if (mLogoAlignment == ALIGN_BOTTOM)
			yOff = mSize.y() - (mLogoSize.y() * 1.1f);
		else
			yOff = (mSize.y() - mLogoSize.y()) / 2;
		break;
	case CarouselType::HORIZONTAL:
	default:
		logoSpacing[0] = ((mSize.x() - (mLogoSize.x() * mMaxLogoCount)) / (mMaxLogoCount)) + mLogoSize.x();
		xOff = (mSize.x() - mLogoSize.x()) / 2.f - (mCamOffset * logoSpacing[0]);

		if (mLogoAlignment == ALIGN_TOP)
			yOff = mLogoSize.y() / 10.f;
		else if (mLogoAlignment == ALIGN_BOTTOM)
			yOff = mSize.y() - (mLogoSize.y() * 1.1f);
		else
			yOff = (mSize.y() - mLogoSize.y()) / 2.f;
		break;
	}

	if (mLogoPos.x() >= 0)
		xOff = mLogoPos.x() - (mType == CarouselType::HORIZONTAL ? (mCamOffset * logoSpacing[0]) : 0);

	if (mLogoPos.y() >= 0)
		yOff = mLogoPos.y() - (mType == CarouselType::VERTICAL ? (mCamOffset * logoSpacing[1]) : 0);

	int center = (int)(mCamOffset);
	int logoCount = Math::min(mMaxLogoCount, (int)mEntries.size());

	// Adding texture loading buffers depending on scrolling speed and status
	int bufferIndex = Math::max(0, Math::min(2, getScrollingVelocity() + 1));
	int bufferLeft = logoBuffersLeft[bufferIndex];
	int bufferRight = logoBuffersRight[bufferIndex];

	if (logoCount == 1 && mCamOffset == 0)
	{
		bufferLeft = 0;
		bufferRight = 0;
	}

	auto renderLogo = [this, carouselTrans, logoSpacing, xOff, yOff](int i)
	{
		int index = i % (int)mEntries.size();
		if (index < 0)
			index += (int)mEntries.size();

		Transform4x4f logoTrans = carouselTrans;

		if (mType == CarouselType::HORIZONTAL && mLogoScale != 1.0f && mScaledSpacing != 0.0f)
		{
			auto logoDiffX = ((logoSpacing[0] * mLogoScale) - logoSpacing[0]) / 2.0f * mScaledSpacing;

			if (index == mCursor)
				logoTrans.translate(Vector3f(i * logoSpacing[0] + xOff, i * logoSpacing[1] + yOff, 0));
			else if (i < mCursor || (mCursor == 0 && index > mMaxLogoCount))
				logoTrans.translate(Vector3f(i * logoSpacing[0] + xOff - logoDiffX, i * logoSpacing[1] + yOff, 0));
			else
				logoTrans.translate(Vector3f(i * logoSpacing[0] + xOff + logoDiffX, i * logoSpacing[1] + yOff, 0));
		}
		else
			logoTrans.translate(Vector3f(i * logoSpacing[0] + xOff, i * logoSpacing[1] + yOff, 0));

		float distance = i - mCamOffset;

		float scale = 1.0f + ((mLogoScale - 1.0f) * (1.0f - fabs(distance)));
		scale = Math::min(mLogoScale, Math::max(1.0f, scale));
		scale /= mLogoScale;

		int opref = (Math::clamp(mMinLogoOpacity, 0, 1) * 255);

		int opacity = (int)Math::round(opref + ((0xFF - opref) * (1.0f - fabs(distance))));
		opacity = Math::max((int)opref, opacity);

		ensureLogo(mEntries.at(index));

		const std::shared_ptr<GuiComponent>& comp = mEntries.at(index).data.logo;
		if (mType == CarouselType::VERTICAL_WHEEL || mType == CarouselType::HORIZONTAL_WHEEL)
		{
			comp->setRotationDegrees(mLogoRotation * distance);
			comp->setRotationOrigin(mLogoRotationOrigin);
		}

		if (!mAnyLogoHasOpacityStoryboard)
			comp->setOpacity((unsigned char)opacity);

		if (!mAnyLogoHasScaleStoryboard)
			comp->setScale(scale);

		comp->render(logoTrans);
	};

	std::vector<int> activePositions;
	for (int i = center - logoCount / 2 + bufferLeft; i <= center + logoCount / 2 + bufferRight; i++)
	{
		int index = i % (int)mEntries.size();
		if (index < 0)
			index += (int)mEntries.size();

		if (index == mCursor)
			activePositions.push_back(i);
		else
			renderLogo(i);
	}

	for (auto activePos : activePositions)
		renderLogo(activePos);
}
