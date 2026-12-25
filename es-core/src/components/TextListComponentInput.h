#pragma once

#include "components/TextListComponent.h"
#include "es_rust_text.h"

template <typename T>
bool TextListComponent<T>::input(InputConfig* config, Input input)
{
	if (size() > 0)
	{
		if (input.value != 0)
		{
			if (config->isMappedLike("down", input))
			{
				listInput(1);
				return true;
			}

			if (config->isMappedLike("up", input))
			{
				listInput(-1);
				return true;
			}
			if (config->isMappedTo("pagedown", input))
			{
				listInput(10);
				return true;
			}

			if (config->isMappedTo("pageup", input))
			{
				listInput(-10);
				return true;
			}
		}
		else
		{
			if (config->isMappedLike("down", input) || config->isMappedLike("up", input) ||
			    config->isMappedLike("pagedown", input) || config->isMappedLike("pageup", input))
			{
				stopScrolling();
			}
		}
	}

	return GuiComponent::input(config, input);
}

template <typename T>
void TextListComponent<T>::update(int deltaTime)
{
	if (mTimeHoldingButton >= 0)
	{
		mTimeHoldingButton += deltaTime;

		if (mTimeHoldingButton >= HOLD_TIME)
		{
			mTimeHoldingButton = -1;
			mHotRow = -1;
			mPressedPoint = Vector2i(-1, -1);

			longMouseClick.invoke([&](ILongMouseClickEvent* c)
			    { c->onLongMouseClick(this); });
		}
	}

	mScrollbar.update(deltaTime);

	if (!mItemTemplate.type.empty() && !mEntries.empty())
	{
		// only the rows the camera shows update, as they render
		int first, end;
		getRowRange(getRowHeight(), first, end);
		for (int i = first; i < end; i++)
		{
			auto& entry = mEntries.at(i);
			if (entry.data.itemTemplate && entry.data.itemTemplate->isShowing())
				entry.data.itemTemplate->update(deltaTime);
		}
	}

	listUpdate(deltaTime);

	if (!isScrolling() && size() > 0)
	{
		// always reset the marquee offsets
		mMarqueeOffset = 0;
		mMarqueeOffset2 = 0;

		const std::string& name = mEntries.at((unsigned int)mCursor).name;

		// Measure the selected name only when it changes, not on every animation frame.
		if (name != mMarqueeText)
		{
			mMarqueeText = name;
			if (mUppercase)
				mMarqueeText = Utils::String::toUpper(mMarqueeText);

			mMarqueeTextLength = mFont->sizeText(mMarqueeText).x();
		}

		// if we're not scrolling and this object's text goes outside our size, marquee it!
		const EsMovingLine line = { mMarqueeTextLength, mSize.x() - mHorizontalMargin * 2, mFont->getAlphabetWidth(), 3000.0f };
		EsMoving moving = { mMarqueeOffset, mMarqueeOffset2, mMarqueeTime };
		es_moving_go_around(&moving, deltaTime, &line);
		mMarqueeOffset = moving.offset;
		mMarqueeOffset2 = moving.second;
		mMarqueeTime = moving.time;
	}

	GuiComponent::update(deltaTime);
}

// list management stuff
