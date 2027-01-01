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
#include "es_rust_carousel_component.h"
#include "utils/RustText.h"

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

	const EsCarouselLogoCalls calls = { this, [](void* context, EsCarouselLogoCall call, int32_t index, EsText name) -> bool
		{
		    auto* self = static_cast<CarouselComponent*>(context);
		    const bool has = es_carousel_component_valid_index(index, (int32_t)self->mEntries.size()) && self->mEntries[index].data.logo;
		    switch (call)
		    {
		    case EsCarouselLogoCall::Has:
			    return has;
		    case EsCarouselLogoCall::Select:
			    return has && self->mEntries[index].data.logo->selectStoryboard(Utils::RustText::text(name));
		    case EsCarouselLogoCall::Deselect:
			    if (has)
				    self->mEntries[index].data.logo->deselectStoryboard();
			    return has;
		    case EsCarouselLogoCall::Start:
			    if (has)
				    self->startLogoStoryboard(*self->mEntries[index].data.logo);
			    return has;
		    }
		    return false;
		} };
	es_carousel_component_cursor_storyboards((int32_t)mEntries.size(), mLastCursor, mCursor, &calls);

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
