// Carousel updates: only the logos the render pass draws (getLogoRange()), plus
// the selected one. A logo that leaves the range while a storyboard plays keeps
// that storyboard running to its end (updateOffscreenLogos()).
#include "CarouselComponent.h"
#include "math/Misc.h"
#include "es_rust_carousel_component.h"

void CarouselComponent::startLogoStoryboard(GuiComponent& logo)
{
	logo.startStoryboard();
	mLogoStoryboardsRunning = true;
}

void CarouselComponent::updateItems()
{
	es_carousel_set_items(state(), static_cast<int32_t>(mEntries.size()), mCursor, getScrollingVelocity());
}

// Logos outside the camera only finish their storyboards
void CarouselComponent::updateOffscreenLogos(int deltaTime, int start, int visible)
{
	const int count = (int)mEntries.size();
	mLogoStoryboardsRunning = false;
	for (int i = 0; i < count; ++i)
	{
		const auto& logo = mEntries[i].data.logo;
		if (!logo)
			continue;

		const bool updated = es_carousel_logo_updated(i, count, start, visible, mCursor);
		mLogoStoryboardsRunning |= logo->updatePendingStoryboards(deltaTime, updated);
	}
}

// Only the logos the camera shows update, as they render
void CarouselComponent::update(int deltaTime)
{
	const int count = (int)mEntries.size();
	if (count > 0)
	{
		int32_t seen[2];
		updateItems();
		es_carousel_seen(state(), seen);
		const auto [start, visible] = seen;
		for (int i = 0, index = start; i < visible; i++, index = (index + 1) % count)
		{
			if (mEntries[index].data.logo)
				mEntries[index].data.logo->update(deltaTime);
		}

		// a jump can activate a logo before it reaches the camera
		if (!es_carousel_component_seen_cursor(start, visible, count, mCursor) && es_carousel_component_valid_index(mCursor, count) && mEntries[mCursor].data.logo)
			mEntries[mCursor].data.logo->update(deltaTime);

		if (mLogoStoryboardsRunning)
			updateOffscreenLogos(deltaTime, start, visible);
	}

	listUpdate(deltaTime);

	GuiComponent::update(deltaTime);
}
