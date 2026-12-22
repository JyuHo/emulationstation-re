#include "views/SystemView.h"

// Only the extras on screen update: the selected system, and both sides of a slide or a fade
void SystemView::updateVisibleExtras(int deltaTime)
{
	const int count = (int)mEntries.size();
	if (count == 0)
		return;

	auto wrap = [count](int index)
	{
		index %= count;
		return index < 0 ? index + count : index;
	};

	const int first = wrap((int)mExtrasCamOffset);
	const int last = wrap((int)(mExtrasCamOffset + 0.99999f));
	const int cursor = mCarousel.getCursorIndex();
	const int fading = mExtrasFadeOldCursor;

	auto updateAt = [this, deltaTime](int index)
	{
		for (auto extra : mEntries[index].backgroundExtras)
			extra->update(deltaTime);
	};

	updateAt(first);
	if (last != first)
		updateAt(last);
	if (cursor >= 0 && cursor < count && cursor != first && cursor != last)
		updateAt(cursor);
	if (fading >= 0 && fading < count && fading != first && fading != last && fading != cursor)
		updateAt(fading);
}
