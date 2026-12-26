#pragma once

// The transitions of ViewController before the Rust port, for view_stage_parity_tests.cpp: playViewTransition of
// ViewControllerNavigate.cpp, launch of ViewControllerLaunchRun.cpp and render of ViewControllerInput.cpp, with the
// animations of GuiComponentAnimation.cpp.

#include "math/Misc.h"
#include "math/Transform4x4f.h"
#include "math/Vector2f.h"
#include "math/Vector3f.h"

namespace Renderer
{
	inline int screen[2] = { 1920, 1080 };
	inline int getScreenWidth()
	{
		return screen[0];
	}
	inline int getScreenHeight()
	{
		return screen[1];
	}
}   // namespace Renderer

#include "animations/AnimationController.h"
#include "animations/LambdaAnimation.h"
#include "reference/LaunchAnimation.h"
#include "reference/MoveCameraAnimation.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>

class OldStage
{
  public:
	Transform4x4f mCamera = Transform4x4f::Identity();
	float mFadeOpacity = 0;
	bool mLockInput = false;
	int arrived = 0;
	int ready = 0;
	int back = 0;

	OldStage() = default;
	OldStage(const OldStage&) = delete;
	OldStage& operator=(const OldStage&) = delete;
	~OldStage()
	{
		cancelAnimation(0);
		cancelAnimation(3);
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

	void update(int deltaTime)
	{
		for (auto it = mAnimationMap.cbegin(), next = it; it != mAnimationMap.cend(); it = next)
		{
			++next;
			advanceAnimation(it->first, deltaTime);
		}
	}

	// 0 for instant, 1 for fade, 2 for slide
	void playViewTransition(const Vector3f& target, int transition)
	{
		if (target == -mCamera.translation() && !isAnimationPlaying(0))
			return;

		if (transition == 1)
		{
			cancelAnimation(0);
			auto fadeFunc = [this](float t)
			{ mFadeOpacity = Math::lerp(0, 1, t); };
			const int FADE_DURATION = 240;
			const int FADE_WAIT = 320;
			setAnimation(new LambdaAnimation(fadeFunc, FADE_DURATION), 0, [this, fadeFunc, target]
			    {
				mCamera.translation() = -target;
				++arrived;
				setAnimation(new LambdaAnimation(fadeFunc, 240), 320, nullptr, true); });

			if (target == -mCamera.translation())
			{
				advanceAnimation(0, FADE_DURATION);
				advanceAnimation(0, FADE_WAIT);
				advanceAnimation(0, FADE_DURATION - (int)(mFadeOpacity * FADE_DURATION));
			}
			else
				advanceAnimation(0, (int)(mFadeOpacity * FADE_DURATION));
		}
		else if (transition == 2)
		{
			cancelAnimation(0);   // was not there: a fade that a slide replaced stayed on the screen
			mFadeOpacity = 0;
			setAnimation(new MoveCameraAnimation(mCamera, target));
			++arrived;
		}
		else
		{
			cancelAnimation(0);   // the same
			mFadeOpacity = 0;
			setAnimation(new LambdaAnimation([this, target](float)
			    { mCamera.translation() = -target; }, 1));
			++arrived;
		}
	}

	static std::string style(std::string transition_style, const std::string& lists, bool isInstant)
	{
		if (transition_style.empty() || transition_style == "auto")
			transition_style = lists;
		if (isInstant)
			transition_style = "instant";
		if (transition_style == "auto")
			transition_style = "fast slide";
		if (transition_style == "fade & slide")
			transition_style = "slide";
		return transition_style;
	}

	// Returns keepSplash
	bool launch(const std::string& transition_style, Vector3f center, const Vector2f& targetSize, const Vector3f& view, bool isBiosMissing)
	{
		float zoom = 1.0f;
		if (targetSize.x() > 0 && targetSize.y() > 0)
			zoom = Math::clamp(Math::min(Renderer::getScreenWidth() / targetSize.x(), Renderer::getScreenHeight() / targetSize.y()), 1.0f, 4.25f);

		Transform4x4f origCamera = mCamera;
		origCamera.translation() = -view;
		center += view;
		mLockInput = true;

		const bool keepSplash = (transition_style != "slide" && transition_style != "fast slide") || zoom <= 1.0f;
		const auto end = [this]
		{
			mLockInput = false;
			++back;
		};
		if (transition_style == "fade" || transition_style == "fast fade")
		{
			const int fadeDuration = (transition_style == "fast fade") ? 400 : 800;
			auto fadeFunc = [this](float t)
			{ mFadeOpacity = Math::lerp(0.0f, 1.0f, t); };
			setAnimation(new LambdaAnimation(fadeFunc, fadeDuration), 0, [this, fadeFunc, end]
			    {
				++ready;
				setAnimation(new LambdaAnimation(fadeFunc, 800), 0, end, true, 3); });
			return keepSplash;
		}

		const bool isSlide = transition_style == "slide" || transition_style == "fast slide";
		const int duration = isSlide ? (transition_style == "fast slide" ? 750 : 1500) : 10;
		setAnimation(new LaunchAnimation(mCamera, mFadeOpacity, center, duration, zoom), 0, [this, origCamera, center, zoom, isSlide, isBiosMissing, end]
		    {
			++ready;
			setAnimation(new LaunchAnimation(mCamera, origCamera, mFadeOpacity, center, isSlide ? 600 : 10, zoom), isSlide && !isBiosMissing ? 250 : 0, end, true, 3); });
		return keepSplash;
	}

	unsigned char helpOpacity() const
	{
		return mLockInput ? (unsigned char)((1.0f - sqrtf(mFadeOpacity)) * 255) : 255;
	}

	static bool shows(const Transform4x4f& trans, const Vector3f& guiStart, const Vector2f& size)
	{
		Transform4x4f transInverse;
		transInverse.invert(trans);
		Vector3f viewStart = transInverse.translation();
		Vector3f viewEnd = transInverse * Vector3f((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight(), 0);
		Vector3f guiEnd = guiStart + Vector3f(size.x(), size.y(), 0);
		return guiEnd.x() > viewStart.x() && guiEnd.y() > viewStart.y() && guiStart.x() < viewEnd.x() && guiStart.y() < viewEnd.y();
	}

  private:
	void setAnimation(Animation* anim, int delay = 0, std::function<void()> finishedCallback = nullptr, bool reverse = false, int slot = 0)
	{
		auto it = mAnimationMap.find(slot);
		if (it != mAnimationMap.cend())
		{
			// its callback can put another one in the slot
			auto old = std::move(it->second);
			mAnimationMap.erase(it);
			old.reset();
		}
		mAnimationMap[slot] = std::make_unique<AnimationController>(anim, delay, std::move(finishedCallback), reverse);
	}

	void advanceAnimation(int slot, int time)
	{
		auto it = mAnimationMap.find(slot);
		if (it == mAnimationMap.cend() || !it->second->update(time))
			return;
		auto over = std::move(it->second);
		mAnimationMap.erase(it);
		over.reset();
	}

	std::map<int, std::unique_ptr<AnimationController>> mAnimationMap;
};
