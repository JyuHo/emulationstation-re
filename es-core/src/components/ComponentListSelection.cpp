#include "components/ComponentList.h"

#include "LocaleES.h"
#include "TextToSpeech.h"
#include "components/OptionListComponent.h"
#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "components/TextComponent.h"
#include "utils/StringUtil.h"

#include <cstdio>

void ComponentList::onCursorChanged(const CursorState& state)
{
	mScrollbar.onCursorChanged();

	// update the selector bar position
	// in the future this might be animated
	mSelectorBarOffset = 0;
	for (int i = 0; i < mCursor; i++)
		mSelectorBarOffset += getRowHeight(mEntries.at(i).data);

	updateCameraOffset();

	// this is terribly inefficient but we don't know what we came from so...
	if (mFocused && mCursor >= 0 && mCursor < size())
	{
		for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
			for (const auto& elt : it->data.elements)
				elt.component->onFocusLost();

		for (const auto& elt : mEntries.at(mCursor).data.elements)
			elt.component->onFocusGained();
	}

	if (mCursorChangedCallback)
		mCursorChangedCallback(state);

	updateHelpPrompts();

	// tts
	if (state == CURSOR_STOPPED && mOldCursor != mCursor)
		saySelectedLine();
}

void ComponentList::saySelectedLine()
{
	if (mReadOnly)
		return;

	int n = 0;

	if (!(mCursor >= 0 && mCursor < (int)mEntries.size()))
		return;

	mOldCursor = mCursor;
	for (auto& element : mEntries.at(mCursor).data.elements)
	{
		if (element.component->isKindOf<TextComponent>())
		{
			TextToSpeech::getInstance()->say(element.component->getValue(), n > 0);
			n++;
		}
		if (element.component->isKindOf<SliderComponent>())
		{
			SliderComponent* slider = dynamic_cast<SliderComponent*>(element.component.get());
			if (slider == nullptr)
				continue;

			float v = slider->getValue();
			char strval[32];
			snprintf(strval, 32, "%.0f", v);
			TextToSpeech::getInstance()->say(std::string(strval) + _(slider->getSuffix().c_str()), n > 0);
			n++;
		}
		if (element.component->isKindOf<SwitchComponent>())
		{
			TextToSpeech::getInstance()->say(((SwitchComponent*)element.component.get())->getState() ? _("ENABLED") : _("DISABLED"), n > 0);
			n++;
		}
		if (element.component->isKindOf<OptionListComponent<std::string>>())
		{
			OptionListComponent<std::string>* optionList = dynamic_cast<OptionListComponent<std::string>*>(element.component.get());
			if (optionList == nullptr)
				continue;

			if (optionList->IsMultiSelect())
				TextToSpeech::getInstance()->say(Utils::String::join(optionList->getSelectedObjects(), ", "));
			else
				TextToSpeech::getInstance()->say(optionList->getSelectedName(), n > 0);

			n++;
		}
	}
}

void ComponentList::updateCameraOffset()
{
	// move the camera to scroll
	const float totalHeight = getTotalRowHeight();
	if (totalHeight > mSize.y() && mCursor < (int)mEntries.size())
	{
		float target = mSelectorBarOffset + getRowHeight(mEntries.at(mCursor).data) / 2 - (mSize.y() / 2);

		// clamp it
		mCameraOffset = 0;
		unsigned int i = 0;
		while (mCameraOffset < target && i < mEntries.size())
		{
			mCameraOffset += getRowHeight(mEntries.at(i).data);
			i++;
		}

		if (mCameraOffset < 0)
			mCameraOffset = 0;
		else if (mCameraOffset + mSize.y() > totalHeight)
			mCameraOffset = totalHeight - mSize.y();
	}
	else
		mCameraOffset = 0;
}
