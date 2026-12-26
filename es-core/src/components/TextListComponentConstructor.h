#pragma once

#include "components/TextListComponent.h"

template <typename T>
TextListComponent<T>::TextListComponent(Window* window)
    : IList<TextListData, T>(window), mOptions(es_text_list_init(state())), mSelectorImage(window), mScrollbar(window)
{
	mLastCursor = -1;
	mLastCursorState = CursorState::CURSOR_STOPPED;

	mUppercase = false;
	setFont(Font::get(FONT_SIZE_MEDIUM));
	setSelectorHeight(mFont->getSize() * 1.5f);

	mGlowColor = 0;
	mGlowSize = 2;
	mGlowOffset = Vector2f::Zero();
}
