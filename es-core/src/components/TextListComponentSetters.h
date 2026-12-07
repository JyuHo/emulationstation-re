#pragma once

#include "components/TextListComponent.h"

template <typename T>
std::string TextListComponent<T>::getThemeTypeName()
{
	return "textlist";   // theme element type
}

template <typename T>
void TextListComponent<T>::setAlignment(Alignment align)
{
	mAlignment = align;   // horizontal alignment
}

template <typename T>
void TextListComponent<T>::setCursorChangedCallback(const std::function<void(CursorState state)>& func)
{
	mCursorChangedCallback = func;   // notify the view
}

template <typename T>
void TextListComponent<T>::setFont(const std::shared_ptr<Font>& font)
{
	mFont = font;   // new text font
	mMarqueeText.clear();
	for (auto it = mEntries.begin(); it != mEntries.end(); it++)
		it->data.textCache.reset();   // metrics changed
}

template <typename T>
void TextListComponent<T>::setUppercase(bool uppercase)
{
	mUppercase = uppercase;   // theme forceUppercase
	mMarqueeText.clear();
	for (auto it = mEntries.begin(); it != mEntries.end(); it++)
		it->data.textCache.reset();
}

template <typename T>
void TextListComponent<T>::setSelectorHeight(float selectorScale)
{
	mSelectorHeight = selectorScale;   // selector geometry
}

template <typename T>
void TextListComponent<T>::setSelectorOffsetY(float selectorOffsetY)
{
	mSelectorOffsetY = selectorOffsetY;   // vertical nudge
}

template <typename T>
void TextListComponent<T>::setSelectorColor(unsigned int color)
{
	mSelectorColor = color;   // gradient start
}

template <typename T>
void TextListComponent<T>::setSelectorColorEnd(unsigned int color)
{
	mSelectorColorEnd = color;   // gradient end
}

template <typename T>
void TextListComponent<T>::setSelectorColorGradientHorizontal(bool horizontal)
{
	mSelectorColorGradientHorizontal = horizontal;   // gradient direction
}

template <typename T>
void TextListComponent<T>::setSelectedColor(unsigned int color)
{
	mSelectedColor = color;   // selected text
}

template <typename T>
void TextListComponent<T>::setColor(unsigned int id, unsigned int color)
{
	mColors[id] = color;   // row palette
}

template <typename T>
void TextListComponent<T>::setLineSpacing(float lineSpacing)
{
	mLineSpacing = lineSpacing;   // row height factor
}

template <typename T>
void TextListComponent<T>::setBonusTextColor(unsigned int color)
{
	mBonusColor = color;   // extra text
	mHasBonusColor = true;
}

template <typename T>
void TextListComponent<T>::setBonusSelectedTextColor(unsigned int color)
{
	mBonusSelectedColor = color;   // selected extra text
	mHasBonusSelectedColor = true;
}

template <typename T>
void TextListComponent<T>::resetLastCursor()
{
	mLastCursor = -1;   // force the next announcement
}

template <typename T>
int TextListComponent<T>::getLastCursor()
{
	return mLastCursor;   // last announced row
}

template <typename T>
void TextListComponent<T>::onScroll(int amt)
{
	if (!mScrollSound.empty())
		Sound::get(mScrollSound)->play();   // scroll feedback
}
