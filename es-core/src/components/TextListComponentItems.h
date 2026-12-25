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
	const EsListRows rows = { (int)mEntries.size(), getRowHeight(), mSize.y() };
	mCameraOffset = es_list_camera(&rows, mCursor);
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
