#include "components/ComponentList.h"

#include "LocaleES.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"

void ComponentList::onFocusLost()
{
	es_strip_set_focused(state(), false);

	if (size())
	{
		for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
			for (const auto& elt : it->data.elements)
				elt.component->onFocusLost();
	}
}

void ComponentList::onFocusGained()
{
	es_strip_set_focused(state(), true);

	if (size())
	{
		for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
			for (const auto& elt : it->data.elements)
				elt.component->onFocusLost();

		for (const auto& elt : mEntries.at(mCursor).data.elements)
			elt.component->onFocusGained();
	}
}

void ComponentList::update(int deltaTime)
{
	mScrollbar.update(deltaTime);

	listUpdate(deltaTime);

	if (size())
	{
		if (mUpdateType == ComponentListFlags::UpdateType::UPDATE_ALWAYS)
		{
			for (auto& entry : mEntries)
				for (auto it = entry.data.elements.cbegin(); it != entry.data.elements.cend(); it++)
					it->component->update(deltaTime);
		}
		else if (mUpdateType == ComponentListFlags::UpdateType::UPDATE_WHEN_SELECTED)
		{
			// update our currently selected row
			for (auto it = mEntries.at(mCursor).data.elements.cbegin(); it != mEntries.at(mCursor).data.elements.cend(); it++)
				it->component->update(deltaTime);
		}
	}
}

void ComponentList::textInput(const char* text)
{
	if (!size())
		return;

	mEntries.at(mCursor).data.elements.back().component->textInput(text);
}

std::vector<HelpPrompt> ComponentList::getHelpPrompts()
{
	if (!size())
		return std::vector<HelpPrompt>();

	std::vector<HelpPrompt> prompts = mEntries.at(mCursor).data.elements.back().component->getHelpPrompts();

	std::vector<EsText> promptKeys;
	promptKeys.reserve(prompts.size());
	for (const auto& prompt : prompts)
		promptKeys.push_back(Utils::RustText::view(prompt.first));

	if (es_components_list_move_prompt((size_t)size(), { promptKeys.data(), promptKeys.size() }))
		prompts.push_back(HelpPrompt("up/down", _("CHOOSE")));

	return prompts;
}

bool ComponentList::moveCursor(int amt)
{
	bool ret = listInput(amt);
	listInput(0);
	return ret;
}

std::string ComponentList::getSelectedUserData()
{
	if (es_components_cursor_in_range(mCursor, (int)mEntries.size()))
		return mEntries[mCursor].object;

	return "";
}
