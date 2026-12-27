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
	updateRows();
	es_text_list_follow(state());
}

template <typename T>
void TextListComponent<T>::updateRows()
{
	es_text_list_set_rows(state(), mEntries.size(), mCursor);
}
