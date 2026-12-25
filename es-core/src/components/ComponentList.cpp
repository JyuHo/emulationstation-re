#include "components/ComponentList.h"
#include "LocaleES.h"
#include "TextToSpeech.h"

#include "components/TextComponent.h"
#include "components/SwitchComponent.h"
#include "components/SliderComponent.h"
#include "components/OptionListComponent.h"
#include "InputManager.h"
#include "es_rust.h"

#define TOTAL_HORIZONTAL_PADDING_PX 20

ComponentList::ComponentList(Window* window)
    : IList<ComponentListRow, std::string>(window, ES_LIST_SLOW, ES_LIST_STOP), mScrollbar(window)
{
	mHotRow = -1;
	mPressedRow = -1;
	mPressedPoint = Vector2i(-1, -1);
	mIsDragging = false;

	mSelectorBarOffset = 0;
	mCameraOffset = 0;
	mFocused = false;
	mOldCursor = -1;
	mReadOnly = false;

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

	// Fix group initial cursor position
	if (mCursor == 0 && mEntries.size() == 2 && !mEntries[0].data.selectable)
		setCursorHere = true;

	if (setCursorHere)
	{
		mCursor = (int)mEntries.size() - 1;
		onCursorChanged(CURSOR_STOPPED);
	}
	else if (mFocused && mCursor == 0 && mEntries.size() == 1)
		onCursorChanged(CURSOR_STOPPED);
}

void ComponentList::removeLastRowIfGroup()
{
	int index = mEntries.size() - 1;
	if (index < 0)
		return;

	if (mEntries.at(index).data.group)
		mEntries.erase(mEntries.begin() + index);
}

void ComponentList::addGroup(const std::string& label, bool forceVisible)
{
	auto theme = ThemeData::getMenuTheme();
	if (!forceVisible && !theme->Group.visible)
		return;

	ComponentListRow row;

	auto group = std::make_shared<TextComponent>(mWindow, label, theme->Group.font, theme->Group.color);

	if (EsLocale::isRTL() && ((Alignment)theme->Group.alignment) == Alignment::ALIGN_LEFT)
		group->setHorizontalAlignment(Alignment::ALIGN_RIGHT);
	else
		group->setHorizontalAlignment((Alignment)theme->Group.alignment);

	group->setBackgroundColor(theme->Group.backgroundColor);   // 0x00000010
	if (theme->Group.backgroundColor != 0)
		group->setRenderBackground(true);

	group->setLineSpacing(theme->Group.lineSpacing);
	group->setPadding(Vector4f(TOTAL_HORIZONTAL_PADDING_PX / 2, 0, TOTAL_HORIZONTAL_PADDING_PX / 2, 0));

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

	updateCameraOffset();
}

int ComponentList::onBeforeScroll(int cursor, int direction)
{
	std::vector<EsMenuRow> rows;
	rows.reserve(mEntries.size());
	for (const auto& entry : mEntries)
		rows.push_back({ entry.data.selectable });

	return es_menu_selectable({ rows.data(), rows.size() }, cursor, direction, mCursor);
}
