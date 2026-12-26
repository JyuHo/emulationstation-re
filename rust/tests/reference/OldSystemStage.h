#pragma once

// onCursorChanged of SystemViewCursorMove.cpp before the Rust port, for system_view_parity_tests.cpp.

#include "math/Misc.h"
#include "reference/OldAnimations.h"
#include "reference/OldSystemView.h"

#include <string>

class OldSystemStage : public OldAnimations
{
  public:
	OldSystemView::View place;
	int mExtrasFadeOldCursor = -1;
	int mLastCursor = 0;
	unsigned char infoOpacity = 0;
	int said = 0;
	int activated = 0;
	int texts = 0;
	int arrived = 0;

	void onCursorChanged(int mCursor, int count, const std::string& transition_style, bool move_carousel, float speed, float mSystemInfoDelay, bool hasStoryBoard)
	{
		const float endPos = nearest(place.mCamOffset, (float)mCursor, (float)count);
		cancelAnimation(1);
		cancelAnimation(2);

		const bool goFast = transition_style == "instant" || mSystemInfoDelay == 0;
		const float infoStartOpacity = infoOpacity / 255.f;
		setAnimation(new LambdaAnimation([infoStartOpacity, this](float t)
		                 { infoOpacity = (unsigned char)(Math::lerp(infoStartOpacity, 0.f, t) * 255); },
		                 (int)(infoStartOpacity * (goFast ? 10 : 150))),
		    0, [this]
		    { ++texts; }, false, 1);
		if (!hasStoryBoard)
			setAnimation(new LambdaAnimation([this](float t)
			                 { infoOpacity = (unsigned char)(Math::lerp(0.f, 1.f, t) * 255); }, goFast ? 10 : 300),
			    goFast ? 0 : mSystemInfoDelay, nullptr, false, 2);

		if (endPos == place.mCamOffset && endPos == place.mExtrasCamOffset)
			return;
		++said;
		if (mLastCursor == mCursor)
			return;

		const int oldCursor = mLastCursor;
		mLastCursor = mCursor;
		const float startPos = place.mCamOffset;
		OldSystemView::View copy = place;
		const float duration = copy.move(transition_style, startPos, endPos, (float)count, move_carousel, 0, speed);
		const bool isFade = transition_style == "fade" || transition_style == "fade & slide";
		++activated;
		setAnimation(new LambdaAnimation([=, this](float t)
		                 {
			                 place.move(transition_style, startPos, endPos, (float)count, move_carousel, t, speed);
			                 mExtrasFadeOldCursor = isFade ? oldCursor : -1; },
		                 duration),
		    0, [this]
		    {
			place.mExtrasFadeOpacity = 0.0f;
			place.mExtrasFadeMove = 0.0f;
			mExtrasFadeOldCursor = -1;
			++arrived; }, false, 0);
	}

	static float nearest(float startPos, float endPos, float posMax)
	{
		// directly
		float target = endPos;
		float dist = std::abs(endPos - startPos);
		if (std::abs(target - posMax - startPos) < dist)
			return target - posMax;   // loops around the start (max - 1 -> -1)
		if (std::abs(target + posMax - startPos) < dist)
			return target + posMax;   // loops around the end (0 -> max)
		return target;
	}
};
