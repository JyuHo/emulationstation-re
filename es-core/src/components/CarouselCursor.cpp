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

	if (mCursorChangedCallback)
		mCursorChangedCallback(state);

	mLastCursor = mCursor;
	mLastCursorState = state;

	moveToCursor();
}

// The shortest way can go over an end of the carousel
void CarouselComponent::moveToCursor()
{
	const bool slides = es_carousel_slides(Settings::getInstance()->getBool("MoveCarousel"), Settings::PowerSaverMode() == "instant");
	const auto transition = es_systems_transition(Utils::RustText::view(Settings::TransitionStyle()), Utils::RustText::view(mDefaultTransition));
	const int duration = es_carousel_transition_duration(slides, transition == ES_SYSTEMS_INSTANT, mTransitionSpeed);

	updateItems();
	es_carousel_aim(this->state());
	setAnimation(new LambdaAnimation([this, slides](float t)
	                 { es_carousel_go(this->state(), t, slides); },
	                 duration),
	    0);
}
