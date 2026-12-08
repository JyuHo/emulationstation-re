#pragma once

#include "components/TextListComponent.h"

template <typename T>
// Opacity is forwarded to every instantiated item template so fade animations
// cover the whole list, not only the base text.
void TextListComponent<T>::setOpacity(unsigned char opacity)
{
	IList<TextListData, T>::setOpacity(opacity);

	if (!mItemTemplate.type.empty())
	{
		for (unsigned int i = 0; i < mEntries.size(); i++)
		{
			auto& entry = mEntries.at(i);
			if (entry.data.itemTemplate != nullptr)
				entry.data.itemTemplate->setOpacity(opacity);
		}
	}
}

template <typename T>
// Show/hide notifications are forwarded to the item templates.
void TextListComponent<T>::onShow()
{
	IList<TextListData, T>::onShow();

	if (!mItemTemplate.type.empty())
	{
		for (unsigned int i = 0; i < mEntries.size(); i++)
		{
			auto& entry = mEntries.at(i);
			if (entry.data.itemTemplate)
				entry.data.itemTemplate->onShow();
		}
	}

	mMarqueeOffset = 0;
	mMarqueeOffset2 = 0;
	mMarqueeTime = 0;

	mScrollbar.onCursorChanged();
}

template <typename T>
void TextListComponent<T>::onHide()
{
	IList<TextListData, T>::onHide();

	if (!mItemTemplate.type.empty())
	{
		for (unsigned int i = 0; i < mEntries.size(); i++)
		{
			auto& entry = mEntries.at(i);
			if (entry.data.itemTemplate)
				entry.data.itemTemplate->onHide();
		}
	}
}
