#pragma once

#include "components/TextListComponent.h"

template <typename T>
// Keeps the selector, scrolling, help prompts and text-to-speech in sync when
// the cursor moves.
void TextListComponent<T>::onCursorChanged(const CursorState& state)
{
	mScrollbar.onCursorChanged();

	updateRows();
	es_text_list_stop_text(this->state());
	es_text_list_follow(this->state());

	if (mLastCursor == mCursor && mLastCursorState == state)
		return;

	startTemplateStoryboard(mCursor, "activate");
	if (mLastCursor != mCursor)
		startTemplateStoryboard(mLastCursor, "deactivate");

	if (mCursorChangedCallback)
		mCursorChangedCallback(state);

	mLastCursor = mCursor;
	mLastCursorState = state;
}
