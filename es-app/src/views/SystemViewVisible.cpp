#include "views/SystemView.h"

#include "es_rust.h"

// Only the extras on screen update: the selected system, and both sides of a slide or a fade
void SystemView::updateVisibleExtras(int deltaTime)
{
	int32_t systems[4];
	const size_t count = es_systems_visible(mExtrasCamOffset, mCarousel.getCursorIndex(), mExtrasFadeOldCursor, (int)mEntries.size(), systems);
	for (size_t i = 0; i < count; i++)
		for (auto extra : mEntries[systems[i]].backgroundExtras)
			extra->update(deltaTime);
}
