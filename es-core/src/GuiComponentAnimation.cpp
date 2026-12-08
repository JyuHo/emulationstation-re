#include "GuiComponent.h"

#include <utility>

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
#include "anim/StoryboardAnimator.h"
#include "components/ScrollableContainer.h"
#include "math/Vector2i.h"
#include "Sound.h"
#include "utils/StringUtil.h"
#include "BindingManager.h"

void GuiComponent::setAnimation(Animation* anim, int delay, std::function<void()> finishedCallback, bool reverse, unsigned char slot)
{
	AnimationController* oldAnim = nullptr;

	auto it = mAnimationMap.find(slot);
	if (it != mAnimationMap.cend() && it->second != nullptr)
		oldAnim = it->second;

	if (oldAnim)
		delete oldAnim;

	mAnimationMap[slot] = new AnimationController(anim, delay, std::move(finishedCallback), reverse);
}

bool GuiComponent::stopAnimation(unsigned char slot)
{
	auto it = mAnimationMap.find(slot);
	if (it != mAnimationMap.cend() && it->second != nullptr)
	{
		auto anim = it->second;
		mAnimationMap.erase(it);
		delete anim;
		return true;
	}

	return false;
}

bool GuiComponent::cancelAnimation(unsigned char slot)
{
	auto it = mAnimationMap.find(slot);
	if (it != mAnimationMap.cend() && it->second != nullptr)
	{
		auto anim = it->second;
		anim->removeFinishedCallback();

		mAnimationMap.erase(it);
		delete anim;

		return true;
	}

	return false;
}

bool GuiComponent::finishAnimation(unsigned char slot)
{
	auto it = mAnimationMap.find(slot);
	if (it != mAnimationMap.cend() && it->second != nullptr)
	{
		mAnimationMap[slot]->update(mAnimationMap[slot]->getAnimation()->getDuration() - mAnimationMap[slot]->getTime());

		auto anim = it->second;
		mAnimationMap.erase(it);
		delete anim;
		return true;
	}

	return false;
}

bool GuiComponent::advanceAnimation(unsigned char slot, unsigned int time)
{
	auto it = mAnimationMap.find(slot);
	if (it != mAnimationMap.cend() && it->second != nullptr)
	{
		if (it->second->update(time))
		{
			auto anim = it->second;
			mAnimationMap.erase(it);
			delete anim;
		}

		return true;
	}

	return false;
}

void GuiComponent::stopAllAnimations()
{
	for (auto it = mAnimationMap.cbegin(), next_it = it; it != mAnimationMap.cend(); it = next_it)
	{
		++next_it;
		stopAnimation(it->first);
	}
}

void GuiComponent::cancelAllAnimations()
{
	for (auto it = mAnimationMap.cbegin(), next_it = it; it != mAnimationMap.cend(); it = next_it)
	{
		++next_it;
		cancelAnimation(it->first);
	}
}

bool GuiComponent::isAnimationPlaying(unsigned char slot) const
{
	return mAnimationMap.find(slot) != mAnimationMap.cend();
}

bool GuiComponent::isAnimationReversed(unsigned char slot) const
{
	auto anim = mAnimationMap.find(slot);
	if (anim != mAnimationMap.cend() && anim->second != nullptr)
		return anim->second->isReversed();

	return false;
}

int GuiComponent::getAnimationTime(unsigned char slot) const
{
	auto anim = mAnimationMap.find(slot);
	if (anim != mAnimationMap.cend() && anim->second != nullptr)
		return anim->second->getTime();

	return 0;
}

void GuiComponent::animateTo(Vector2f from, Vector2f to, unsigned int flags, int delay)
{
	setScaleOrigin(Vector2f::Zero());

	if ((flags & AnimateFlags::POSITION) == 0)
		from = to;

	float scale = mScale;
	float opacity = mOpacity;

	float x1 = from.x();
	float x2 = to.x();
	float y1 = from.y();
	float y2 = to.y();

	if (Settings::PowerSaverMode() == "instant" || Settings::TransitionStyle() == "instant")
		setPosition(x2, y2);
	else
	{
		setPosition(x1, y1);

		if ((flags & AnimateFlags::OPACITY) == AnimateFlags::OPACITY)
			setOpacity(0);

		if ((flags & AnimateFlags::SCALE) == AnimateFlags::SCALE)
			setScale(0.0f);

		auto fadeFunc = [this, x1, x2, y1, y2, flags, scale, opacity](float t)
		{
			t -= 1;   // cubic ease out
			float pct = Math::lerp(0, 1, t * t * t + 1);

			if ((flags & AnimateFlags::OPACITY) == AnimateFlags::OPACITY)
				setOpacity(pct * opacity);

			if ((flags & AnimateFlags::SCALE) == AnimateFlags::SCALE)
				setScale(pct * scale);

			float x = (x1 + mSize.x() / 2 - (mSize.x() / 2 * mScale)) * (1 - pct) + (x2 + mSize.x() / 2 - (mSize.x() / 2 * mScale)) * pct;
			float y = (y1 + mSize.y() / 2 - (mSize.y() / 2 * mScale)) * (1 - pct) + (y2 + mSize.y() / 2 - (mSize.y() / 2 * mScale)) * pct;

			if (mScale != 0.0f)
				setPosition(x, y);
		};

		setAnimation(new LambdaAnimation(fadeFunc, delay), 5, [this, x2, y2, flags, scale, opacity]
		    {			
			if ((flags & AnimateFlags::SCALE) == AnimateFlags::SCALE)
				setScale(scale);

			if ((flags & AnimateFlags::OPACITY) == AnimateFlags::OPACITY)
				setOpacity(opacity);

			float x = x2 + mSize.x() / 2 - (mSize.x() / 2 * mScale);
			float y = y2 + mSize.y() / 2 - (mSize.y() / 2 * mScale);
			
			setPosition(x, y);

			mTransformDirty = true; });
	}
}
