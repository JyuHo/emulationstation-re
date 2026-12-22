// Carousel updates: only the logos the render pass draws (getLogoRange()), plus
// the selected one. A logo that leaves the range while a storyboard plays keeps
// that storyboard running to its end (updateOffscreenLogos()).
#include "CarouselComponent.h"
#include "math/Misc.h"

// buffer values for scrolling velocity (left, stopped, right)
const int logoBuffersLeft[] = { -5, -2, -1 };
const int logoBuffersRight[] = { 1, 2, 5 };

void CarouselComponent::startLogoStoryboard(GuiComponent& logo)
{
	logo.startStoryboard();
	mLogoStoryboardsRunning = true;
}

void CarouselComponent::getLogoRange(int& first, int& last)
{
	int center = (int)(mCamOffset);
	int logoCount = Math::min(mMaxLogoCount, (int)mEntries.size());

	// Adding texture loading buffers depending on scrolling speed and status
	int bufferIndex = Math::max(0, Math::min(2, getScrollingVelocity() + 1));
	int bufferLeft = logoBuffersLeft[bufferIndex];
	int bufferRight = logoBuffersRight[bufferIndex];

	if (logoCount == 1 && mCamOffset == 0)
	{
		bufferLeft = 0;
		bufferRight = 0;
	}

	first = center - logoCount / 2 + bufferLeft;
	last = center + logoCount / 2 + bufferRight;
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

		const int offset = i < start ? i + count - start : i - start;
		const bool updated = offset < visible || i == mCursor;
		mLogoStoryboardsRunning |= logo->updatePendingStoryboards(deltaTime, updated);
	}
}

// Only the logos the camera shows update, as they render
void CarouselComponent::update(int deltaTime)
{
	const int count = (int)mEntries.size();
	if (count > 0)
	{
		int first, last;
		getLogoRange(first, last);

		// a short carousel can render the same logo more than once
		const int visible = Math::min(count, last - first + 1);
		const int start = ((first % count) + count) % count;
		bool cursorUpdated = false;
		for (int i = 0, index = start; i < visible; i++, index = (index + 1) % count)
		{
			if (mEntries[index].data.logo)
				mEntries[index].data.logo->update(deltaTime);
			cursorUpdated |= index == mCursor;
		}

		// a jump can activate a logo before it reaches the camera
		if (!cursorUpdated && mCursor >= 0 && mCursor < count && mEntries[mCursor].data.logo)
			mEntries[mCursor].data.logo->update(deltaTime);

		if (mLogoStoryboardsRunning)
			updateOffscreenLogos(deltaTime, start, visible);
	}

	listUpdate(deltaTime);

	GuiComponent::update(deltaTime);
}
