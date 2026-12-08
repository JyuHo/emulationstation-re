// Carousel cursor animation.
//
// update() advances the transition timer and onCursorChanged() starts a new
// one whenever the list selection moves. The offsets computed here are read
// by the render pass to slide logos and backgrounds smoothly, including the
// wrap-around when the carousel loops past its first or last entry.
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

void CarouselComponent::update(int deltaTime)
{
	for (int i = 0; i < (int)mEntries.size(); i++)
	{
		const std::shared_ptr<GuiComponent>& comp = mEntries.at(i).data.logo;
		if (comp != nullptr)
			comp->update(deltaTime);
	}

	listUpdate(deltaTime);

	GuiComponent::update(deltaTime);
}

void CarouselComponent::onCursorChanged(const CursorState& state)
{
	// update help style
	updateHelpPrompts();

	float startPos = mCamOffset;

	float posMax = (float)mEntries.size();
	float target = (float)mCursor;

	// what's the shortest way to get to our target?
	// it's one of these...

	float endPos = target;   // directly
	float dist = abs(endPos - startPos);

	if (abs(target + posMax - startPos) < dist)
		endPos = target + posMax;   // loop around the end (0 -> max)
	if (abs(target - posMax - startPos) < dist)
		endPos = target - posMax;   // loop around the start (max - 1 -> -1)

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
				logo->startStoryboard();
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
				logo->startStoryboard();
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
			logo->startStoryboard();
	}

	Animation* anim;
	bool move_carousel = Settings::getInstance()->getBool("MoveCarousel");
	if (Settings::PowerSaverMode() == "instant")
		move_carousel = false;

	if (transition_style == "fade" || transition_style == "fade & slide")
	{
		anim = new LambdaAnimation([this, startPos, endPos, posMax, move_carousel, transition_style](float t)
		    {
			float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));

			if (f < 0) f += posMax;
			if (f >= posMax) f -= posMax;

			this->mCamOffset = move_carousel ? f : endPos; }, mTransitionSpeed);
	}
	else if (transition_style == "slide")
	{
		anim = new LambdaAnimation([this, startPos, endPos, posMax, move_carousel](float t)
		    {
			    float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));
			    if (f < 0)
				    f += posMax;
			    if (f >= posMax)
				    f -= posMax;

			    this->mCamOffset = move_carousel ? f : endPos; },
		    mTransitionSpeed);
	}
	else   // instant
	{
		anim = new LambdaAnimation([this, startPos, endPos, posMax, move_carousel](float t)
		    {
			    float f = Math::lerp(startPos, endPos, Math::easeOutQuint(t));
			    if (f < 0)
				    f += posMax;
			    if (f >= posMax)
				    f -= posMax;

			    this->mCamOffset = move_carousel ? f : endPos; },
		    move_carousel ? mTransitionSpeed : 1);
	}

	if (mCursorChangedCallback)
		mCursorChangedCallback(state);

	mLastCursor = mCursor;
	mLastCursorState = state;

	setAnimation(anim, 0);
}
