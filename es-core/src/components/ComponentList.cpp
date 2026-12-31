#include "components/ComponentList.h"
#include "LocaleES.h"
#include "TextToSpeech.h"

#include "components/TextComponent.h"
#include "components/SwitchComponent.h"
#include "components/SliderComponent.h"
#include "components/OptionListComponent.h"
#include "InputManager.h"
#include "es_rust.h"
#include "es_rust_core_components_a.h"

ComponentList::ComponentList(Window* window)
    : IList<ComponentListRow, std::string>(window, ES_LIST_SLOW, ES_LIST_STOP), mScrollbar(window)
{
	es_strip_init(state(), false);
	mOldCursor = -1;
	mUpdateType = ComponentListFlags::UPDATE_WHEN_SELECTED;

	mScrollbar.loadFromMenuTheme();
}

void ComponentList::addRow(const ComponentListRow& row, bool setCursorHere, bool updateSize, const std::string& userData)
{
	IList<ComponentListRow, std::string>::Entry e;
	e.name = "";
	e.object = userData;
	e.data = row;

	this->add(e);

	ComponentListRow& data = mEntries.back().data;

	for (auto it = data.elements.cbegin(); it != data.elements.cend(); it++)
		addChild(it->component.get());

	if (updateSize)
	{
		updateElementSize(data);
		updateElementPosition(data);
	}

	switch (es_components_add_row_action(mCursor, mEntries.size(), mEntries[0].data.selectable, es_strip_is_focused(state()), setCursorHere))
	{
	case ES_COMPONENT_ADD_ROW_SELECT_LAST:
		mCursor = (int)mEntries.size() - 1;
		onCursorChanged(CURSOR_STOPPED);
		break;
	case ES_COMPONENT_ADD_ROW_REFRESH:
		onCursorChanged(CURSOR_STOPPED);
		break;
	case ES_COMPONENT_ADD_ROW_NONE:
	default:
		break;
	}
}

void ComponentList::removeLastRowIfGroup()
{
	if (mEntries.empty())
		return;

	if (es_components_remove_last_group(mEntries.size(), mEntries.back().data.group))
		mEntries.pop_back();
}

void ComponentList::addGroup(const std::string& label, bool forceVisible)
{
	auto theme = ThemeData::getMenuTheme();
	if (!es_components_group_visible(forceVisible, theme->Group.visible))
		return;

	ComponentListRow row;

	auto group = std::make_shared<TextComponent>(mWindow, label, theme->Group.font, theme->Group.color);

	group->setHorizontalAlignment((Alignment)es_components_rtl_alignment(EsLocale::isRTL(), (int)theme->Group.alignment));

	group->setBackgroundColor(theme->Group.backgroundColor);   // 0x00000010
	if (theme->Group.backgroundColor != 0)
		group->setRenderBackground(true);

	group->setLineSpacing(theme->Group.lineSpacing);
	group->setPadding(Vector4f(COMPONENT_LIST_ROW_PADDING / 2, 0, COMPONENT_LIST_ROW_PADDING / 2, 0));

	row.addElement(group, true);
	row.selectable = false;
	row.group = true;
	addRow(row);
}

void ComponentList::onSizeChanged()
{
	IList::onSizeChanged();

	float yOffset = 0;
	for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
	{
		updateElementSize(it->data);
		updateElementPosition(it->data, yOffset);
		yOffset += getRowHeight(it->data);
	}

	updateRows();
	es_strip_follow(state());
}

int ComponentList::onBeforeScroll(int cursor, int direction)
{
	updateRows();
	return es_strip_selectable(state(), cursor, direction);
}
