#pragma once

#include "components/TextListComponent.h"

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
	if (es_text_list_is_kept(state(), deltaTime))
		longMouseClick.invoke([&](ILongMouseClickEvent* c)
		    { c->onLongMouseClick(this); });

	mScrollbar.update(deltaTime);

	if (mOptions->hasTemplates && !mEntries.empty())
	{
		// only the rows the camera shows update, as they render
		int32_t seen[2];
		updateRows();
		es_text_list_seen(state(), seen);
		for (int i = seen[0]; i < seen[1]; i++)
		{
			auto& entry = mEntries.at(i);
			if (entry.data.itemTemplate && entry.data.itemTemplate->isShowing())
				entry.data.itemTemplate->update(deltaTime);
		}
	}

	listUpdate(deltaTime);
	updateMarquee(deltaTime);

	GuiComponent::update(deltaTime);
}

template <typename T>
void TextListComponent<T>::updateMarquee(int deltaTime)
{
	if (isScrolling() || size() == 0)
		return;

	// Measure the selected name only when it changes, not on every animation frame.
	const std::string& name = mEntries.at((unsigned int)mCursor).name;
	if (name != mMarqueeText)
	{
		mMarqueeText = name;
		if (mUppercase)
			mMarqueeText = Utils::String::toUpper(mMarqueeText);

		mMarqueeTextLength = mFont->sizeText(mMarqueeText).x();
	}

	es_text_list_move_text(state(), deltaTime, mMarqueeTextLength, mFont->getAlphabetWidth());
}
