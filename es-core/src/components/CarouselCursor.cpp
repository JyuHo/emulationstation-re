// Carousel cursor animation: onCursorChanged() starts a transition whenever the
// selection moves, including the wrap-around past the first or last entry.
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

void CarouselComponent::onCursorChanged(const CursorState& state)
{
	// update help style
	updateHelpPrompts();

	float startPos = mCamOffset;

	float posMax = (float)mEntries.size();
	float target = (float)mCursor;

	// the shortest way can go over an end
	const float endPos = es_carousel_nearest(startPos, target, posMax);

	cancelAnimation(1);
	cancelAnimation(2);

	if (mLastCursor == mCursor)
	{
		if (state == CURSOR_STOPPED && mLastCursorState != state && mCursorChangedCallback)
			mCursorChangedCallback(state);

		mLastCursorState = state;
		return;
	}
	else
		mLastCursorState = state;

	std::string transition_style = Settings::TransitionStyle();
	if (transition_style == "auto")
	{
		if (mDefaultTransition == "instant" || mDefaultTransition == "fade" || mDefaultTransition == "slide" || mDefaultTransition == "fade & slide")
			transition_style = mDefaultTransition;
		else
			transition_style = "slide";
	}

	if (mLastCursor == mCursor)
		return;

	if (!mScrollSound.empty())
		Sound::get(mScrollSound)->play();

	ensureLogos();

	int oldCursor = mLastCursor;

	bool oldCursorHasStoryboard = false;

	if (oldCursor >= 0 && oldCursor < (int)mEntries.size())
	{
		auto logo = mEntries.at(oldCursor).data.logo;
		if (logo)
		{
			if (logo->selectStoryboard("deactivate"))
			{
				startLogoStoryboard(*logo);
				oldCursorHasStoryboard = true;
			}
			else
				logo->deselectStoryboard();
		}
	}

	bool cursorHasStoryboard = false;

	if (mCursor >= 0 && mCursor < (int)mEntries.size())
	{
		auto logo = mEntries.at(mCursor).data.logo;
		if (logo)
		{
			if (logo->selectStoryboard("activate"))
			{
				startLogoStoryboard(*logo);
				cursorHasStoryboard = true;
			}
			else
				logo->deselectStoryboard();
		}
	}

	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		if ((cursorHasStoryboard && i == mCursor) || (oldCursorHasStoryboard && i == oldCursor))
			continue;

		auto logo = mEntries.at(i).data.logo;
		if (logo && logo->selectStoryboard("scroll"))
			startLogoStoryboard(*logo);
	}

	Animation* anim;
	bool move_carousel = Settings::getInstance()->getBool("MoveCarousel");
	if (Settings::PowerSaverMode() == "instant")
		move_carousel = false;

	const bool isAnimated = move_carousel || transition_style == "fade" || transition_style == "fade & slide" || transition_style == "slide";
	anim = new LambdaAnimation([this, startPos, endPos, posMax, move_carousel](float t)
	    { this->mCamOffset = move_carousel ? es_carousel_slide(startPos, endPos, posMax, t) : endPos; },
	    isAnimated ? mTransitionSpeed : 1);

	if (mCursorChangedCallback)
		mCursorChangedCallback(state);

	mLastCursor = mCursor;
	mLastCursorState = state;

	setAnimation(anim, 0);
}
