#include "components/ComponentList.h"

#include "LocaleES.h"
#include "TextToSpeech.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"
#include "components/OptionListComponent.h"
#include "components/SliderComponent.h"
#include "components/SwitchComponent.h"
#include "components/TextComponent.h"
#include "utils/StringUtil.h"

#include <cstdio>

void ComponentList::onCursorChanged(const CursorState& state)
{
	mScrollbar.onCursorChanged();

	updateRows();
	es_strip_select(this->state());

	// this is terribly inefficient but we don't know what we came from so...
	if (es_strip_is_focused(this->state()) && es_components_cursor_in_range(mCursor, size()))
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
	if (!es_components_can_say_selected(es_strip_is_read_only(state()), mCursor, (int)mEntries.size()))
		return;

	int n = 0;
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

			std::string speech;
			es_components_slider_speech(slider->getValue(), Utils::RustText::view(_(slider->getSuffix().c_str())), &speech, Utils::RustText::append);
			TextToSpeech::getInstance()->say(speech, n > 0);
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
