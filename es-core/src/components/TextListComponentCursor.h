#pragma once

#include "components/TextListComponent.h"

template <typename T>
// Keeps the selector, scrolling, help prompts and text-to-speech in sync when
// the cursor moves.
void TextListComponent<T>::onCursorChanged(const CursorState& state)
{
	mMarqueeOffset = 0;
	mMarqueeOffset2 = 0;
	mMarqueeTime = 0;

	mScrollbar.onCursorChanged();

	updateCameraOffset();

	if (mLastCursor != mCursor || mLastCursorState != state)
	{
		if (mCursor >= 0 && mCursor < (int)mEntries.size())
		{
			typename IList<TextListData, T>::Entry& entry = mEntries.at(mCursor);
			if (entry.data.itemTemplate)
			{
				if (entry.data.itemTemplate->selectStoryboard("activate") || entry.data.itemTemplate->selectStoryboard())
				{
					entry.data.itemTemplate->startStoryboard();
					entry.data.itemTemplate->update(0);
				}
			}
		}

		if (mLastCursor >= 0 && mLastCursor != mCursor && mLastCursor < (int)mEntries.size())
		{
			typename IList<TextListData, T>::Entry& entry = mEntries.at(mLastCursor);
			if (entry.data.itemTemplate)
			{
				if (entry.data.itemTemplate->selectStoryboard("deactivate") || entry.data.itemTemplate->selectStoryboard())
				{
					entry.data.itemTemplate->startStoryboard();
					entry.data.itemTemplate->update(0);
				}
			}
		}

		if (mCursorChangedCallback)
			mCursorChangedCallback(state);

		mLastCursor = mCursor;
		mLastCursorState = state;
	}
}
