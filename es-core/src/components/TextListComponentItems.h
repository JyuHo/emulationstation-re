#pragma once

#include "components/TextListComponent.h"

template <typename T>
void TextListComponent<T>::add(const std::string& name, const T& obj, unsigned int color)
{
	assert(color < COLOR_ID_COUNT);

	typename IList<TextListData, T>::Entry entry;
	entry.name = name;
	entry.object = obj;
	entry.data.colorId = color;
	static_cast<IList<TextListData, T>*>(this)->add(entry);
}

template <typename T>
void TextListComponent<T>::onSizeChanged()
{
	IList<TextListData, T>::onSizeChanged();
	updateCameraOffset();
}

template <typename T>
void TextListComponent<T>::updateCameraOffset()
{
	auto rowHeight = getRowHeight();
	auto totalHeight = rowHeight * mEntries.size();

	// move the camera to scroll
	if (totalHeight > mSize.y() && mCursor < (int)mEntries.size())
	{
		mCameraOffset = (rowHeight * mCursor) + ((rowHeight - mSize.y()) / 2.0f);

		if (mCameraOffset < 0)
			mCameraOffset = 0;
		else if (mCameraOffset + mSize.y() > totalHeight)
			mCameraOffset = totalHeight - mSize.y();
	}
	else
		mCameraOffset = 0;
}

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

template <typename T>
float TextListComponent<T>::getRowHeight() const
{
	return mLineCount > 0 ? (mSize.y() / (float)mLineCount) : (Math::max(mFont->getHeight(1.0), (float)mFont->getSize()) * mLineSpacing);
}

template <typename T>
float TextListComponent<T>::getTotalRowHeight() const
{
	return getRowHeight() * mEntries.size();
}
