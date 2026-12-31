#include "components/ComponentTab.h"
#include "components/TextComponent.h"
#include "LocaleES.h"
#include "es_rust_core_components_a.h"
#include "utils/RustText.h"

#define PADDING_PX (Renderer::getScreenWidth() * 0.015f)

// Horizontal tab strip built on IList. Each tab is a ComponentTabItem with its
// own components; the strip keeps a camera offset so the selected tab stays
// visible when the tabs overflow the available width. Layout math lives in
// ComponentTabLayout.cpp and drawing in ComponentTabRender.cpp.
ComponentTab::ComponentTab(Window* window)
    : IList<ComponentTabItem, std::string>(window, ES_LIST_SLOW, ES_LIST_STOP)
{
	es_strip_init(state(), true);
}

void ComponentTab::addTab(const std::string& label, const std::string& value, bool setCursorHere)
{
	auto theme = ThemeData::getMenuTheme();

	ComponentTabItem tab;
	auto grid = std::make_shared<TextComponent>(mWindow, label, theme->Text.font, theme->Text.color, ALIGN_CENTER);
	grid->setPadding(Vector4f(PADDING_PX, 0, PADDING_PX, 0));
	tab.addElement(grid, true);

	addTab(tab, value.empty() ? label : value, setCursorHere);
}

void ComponentTab::addTab(const ComponentTabItem& row, const std::string& value, bool setCursorHere)
{
	IList<ComponentTabItem, std::string>::Entry e;
	e.name = "";
	e.object = value;
	e.data = row;

	this->add(e);

	for (auto it = mEntries.back().data.elements.cbegin(); it != mEntries.back().data.elements.cend(); it++)
		addChild(it->component.get());

	updateElementSize(mEntries.back().data);
	updateElementPosition(mEntries.back().data);

	if (setCursorHere)
	{
		mCursor = (int)mEntries.size() - 1;
		onCursorChanged(CURSOR_STOPPED);
	}
}

void ComponentTab::onSizeChanged()
{
	IList::onSizeChanged();

	for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
	{
		updateElementSize(it->data);
		updateElementPosition(it->data);
	}

	updateTabs();
	es_strip_follow(state());
}

void ComponentTab::onFocusLost()
{
	es_strip_set_focused(state(), false);
}

void ComponentTab::onFocusGained()
{
	es_strip_set_focused(state(), true);
}

bool ComponentTab::input(InputConfig* config, Input input)
{
	if (size() == 0)
		return false;

	// input handler didn't consume the input - try to scroll
	if (config->isMappedLike("left", input))
		return listInput(input.value != 0 ? -1 : 0);
	else if (config->isMappedLike("right", input))
		return listInput(input.value != 0 ? 1 : 0);

	return false;
}

void ComponentTab::update(int deltaTime)
{
	listUpdate(deltaTime);

	if (size())
	{
		// update our currently selected row
		for (auto it = mEntries.at(mCursor).data.elements.cbegin(); it != mEntries.at(mCursor).data.elements.cend(); it++)
			it->component->update(deltaTime);
	}
}

void ComponentTab::onCursorChanged(const CursorState& state)
{
	updateTabs();
	es_strip_select(this->state());

	// this is terribly inefficient but we don't know what we came from so...
	if (size())
	{
		for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
			it->data.elements.back().component->onFocusLost();

		mEntries.at(mCursor).data.elements.back().component->onFocusGained();
	}

	if (mCursorChangedCallback)
		mCursorChangedCallback(state);

	updateHelpPrompts();
}

void ComponentTab::textInput(const char* text)
{
	if (!size())
		return;

	mEntries.at(mCursor).data.elements.back().component->textInput(text);
}

std::vector<HelpPrompt> ComponentTab::getHelpPrompts()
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

bool ComponentTab::moveCursor(int amt)
{
	bool ret = listInput(amt);
	listInput(0);
	return ret;
}
