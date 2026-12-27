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
	mOptions->alignment = static_cast<int8_t>(static_cast<int>(align) - static_cast<int>(ALIGN_CENTER));   // horizontal alignment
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
	mOptions->letters = Math::max(mFont->getHeight(1.0), (float)mFont->getSize());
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
	mOptions->selectorHeight = selectorScale;   // selector geometry
}

template <typename T>
void TextListComponent<T>::setSelectorOffsetY(float selectorOffsetY)
{
	mOptions->selectorTop = selectorOffsetY;   // vertical nudge
}

template <typename T>
void TextListComponent<T>::setSelectorColor(unsigned int color)
{
	mOptions->selector = color;   // gradient start
}

template <typename T>
void TextListComponent<T>::setSelectorColorEnd(unsigned int color)
{
	mOptions->selectorEnd = color;   // gradient end
}

template <typename T>
void TextListComponent<T>::setSelectorColorGradientHorizontal(bool horizontal)
{
	mOptions->isHorizontal = horizontal;   // gradient direction
}

template <typename T>
void TextListComponent<T>::setSelectedColor(unsigned int color)
{
	mOptions->selected = color;   // selected text
}

template <typename T>
void TextListComponent<T>::setColor(unsigned int id, unsigned int color)
{
	mOptions->colors[id] = color;   // row palette
}

template <typename T>
void TextListComponent<T>::setLineSpacing(float lineSpacing)
{
	mOptions->lineSpacing = lineSpacing;   // row height factor
}

template <typename T>
void TextListComponent<T>::setBonusTextColor(unsigned int color)
{
	mOptions->extra = color;   // extra text
	mOptions->hasExtra = true;
}

template <typename T>
void TextListComponent<T>::setBonusSelectedTextColor(unsigned int color)
{
	mOptions->extraSelected = color;   // selected extra text
	mOptions->hasExtraSelected = true;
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
