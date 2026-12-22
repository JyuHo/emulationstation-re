#pragma once

#include "components/TextListComponent.h"

template <typename T>
void TextListComponent<T>::getRowRange(float rowHeight, int& first, int& end) const
{
	first = end = 0;
	if (rowHeight <= 0)
		return;

	const int start = (int)(mCameraOffset / rowHeight);
	const int rows = mLineCount > 0 ? mLineCount : (int)(mSize.y() / rowHeight);
	const int padding = mItemTemplate.type.empty() ? 0 : 2;
	first = Math::max(0, start - padding);
	end = Math::min((int)mEntries.size(), start + rows + 1 + padding);
}
