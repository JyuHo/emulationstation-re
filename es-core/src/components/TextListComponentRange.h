#pragma once

#include "components/TextListComponent.h"

template <typename T>
void TextListComponent<T>::getRowRange(float rowHeight, int& first, int& end) const
{
	const EsListRows rows = { (int)mEntries.size(), rowHeight, mSize.y() };
	int32_t range[2];
	es_list_range(&rows, mCameraOffset, mLineCount, mItemTemplate.type.empty() ? 0 : 2, range);
	first = range[0];
	end = range[1];
}
