#include "GuiComponent.h"
#include "es_rust.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"

#include <utility>

#include "animations/Animation.h"
#include "animations/AnimationController.h"
#include "renderers/Renderer.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include <algorithm>
#include "animations/LambdaAnimation.h"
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

void GuiComponent::animateTo(Vector2f from, Vector2f to, unsigned int flags, int delay)
{
	setScaleOrigin(Vector2f::Zero());

	const float scale = mScale;
	const float opacity = mOpacity;
	const bool instant = es_components_instant_transition(Utils::RustText::view(Settings::PowerSaverMode()), Utils::RustText::view(Settings::TransitionStyle()));
	const EsComponentAppearStart start = es_components_appear_start(&from.x(), &to.x(), flags, instant);

	if (start.isInstant)
	{
		setPosition(to.x(), to.y());
		return;
	}

	from = Vector2f(start.from[0], start.from[1]);
	setPosition(from.x(), from.y());

	if (start.usesOpacity)
		setOpacity(0);

	if (start.usesScale)
		setScale(0.0f);

	const auto show = [this, from, to, start, scale, opacity](float percent, bool isOver)
	{
		EsComponentAppearFrame frame = es_components_appear_frame(&from.x(), &to.x(), start.usesOpacity, start.usesScale, scale, opacity, percent, &mSize.x(), mScale,
		    isOver);
		if (frame.hasOpacity)
			setOpacity(frame.opacity);
		if (frame.hasScale)
			setScale(frame.scale);
		if (frame.hasPosition)
			setPosition(frame.position[0], frame.position[1]);
	};

	setAnimation(new LambdaAnimation([show](float time)
	                 { show(es_component_appearing(time), false); }, delay),
	    5, [this, show]
	    {
		show(1.0f, true);
		mTransformDirty = true; });
}
