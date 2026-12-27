#pragma once

// The animations of GuiComponentAnimation.cpp, for the old code of the views.

#include "animations/AnimationController.h"
#include "animations/LambdaAnimation.h"

#include <functional>
#include <map>
#include <memory>
#include <utility>

class OldAnimations
{
  public:
	OldAnimations() = default;
	OldAnimations(const OldAnimations&) = delete;
	OldAnimations& operator=(const OldAnimations&) = delete;
	~OldAnimations()
	{
		for (int slot = 0; slot < 4; ++slot)
			cancelAnimation(slot);
	}

	bool isAnimationPlaying(int slot) const
	{
		return mAnimationMap.find(slot) != mAnimationMap.cend();
	}

	void cancelAnimation(int slot)
	{
		auto it = mAnimationMap.find(slot);
		if (it == mAnimationMap.cend())
			return;
		it->second->removeFinishedCallback();
		mAnimationMap.erase(it);
	}

	void finishAnimation(int slot)
	{
		auto it = mAnimationMap.find(slot);
		if (it == mAnimationMap.cend())
			return;
		it->second->update(it->second->getAnimation()->getDuration() - it->second->getTime());
		remove(it);
	}

	void update(int deltaTime)
	{
		for (auto it = mAnimationMap.cbegin(), next = it; it != mAnimationMap.cend(); it = next)
		{
			++next;
			advanceAnimation(it->first, deltaTime);
		}
	}

  protected:
	using Animations = std::map<int, std::unique_ptr<AnimationController>>;

	void setAnimation(Animation* anim, int delay = 0, std::function<void()> finishedCallback = nullptr, bool reverse = false, int slot = 0)
	{
		auto it = mAnimationMap.find(slot);
		if (it != mAnimationMap.cend())
			remove(it);
		mAnimationMap[slot] = std::make_unique<AnimationController>(anim, delay, std::move(finishedCallback), reverse);
	}

	void advanceAnimation(int slot, int time)
	{
		auto it = mAnimationMap.find(slot);
		if (it != mAnimationMap.cend() && it->second->update(time))
			remove(it);
	}

  private:
	// Its callback can put another one in the slot
	void remove(Animations::iterator it)
	{
		auto over = std::move(it->second);
		mAnimationMap.erase(it);
		over.reset();
	}

	Animations mAnimationMap;
};
