#include "GuiComponent.h"
#include "es_rust.h"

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

	const float scale = mScale;
	const float opacity = mOpacity;

	if (Settings::PowerSaverMode() == "instant" || Settings::TransitionStyle() == "instant")
	{
		setPosition(to.x(), to.y());
		return;
	}

	setPosition(from.x(), from.y());

	if ((flags & AnimateFlags::OPACITY) == AnimateFlags::OPACITY)
		setOpacity(0);

	if ((flags & AnimateFlags::SCALE) == AnimateFlags::SCALE)
		setScale(0.0f);

	const auto show = [this, from, to, flags, scale, opacity](float percent, bool isOver)
	{
		if ((flags & AnimateFlags::OPACITY) == AnimateFlags::OPACITY)
			setOpacity(percent * opacity);

		if ((flags & AnimateFlags::SCALE) == AnimateFlags::SCALE)
			setScale(percent * scale);

		Vector2f place;
		es_component_growing(&from.x(), &to.x(), &mSize.x(), mScale, percent, &place.x());
		if (mScale != 0.0f || isOver)
			setPosition(place.x(), place.y());
	};

	setAnimation(new LambdaAnimation([show](float time)
	                 { show(es_component_appearing(time), false); }, delay),
	    5, [this, show]
	    {
		show(1.0f, true);
		mTransformDirty = true; });
}
