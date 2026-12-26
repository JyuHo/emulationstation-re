#include "components/ComponentList.h"

#include "es_rust.h"

#include <array>

#define TOTAL_HORIZONTAL_PADDING_PX 20

static std::vector<EsMenuItem> getMenuItems(const ComponentListRow& row)
{
	std::vector<EsMenuItem> items;
	items.reserve(row.elements.size());
	for (const auto& element : row.elements)
		items.push_back({ { element.component->getSize().x(), element.component->getSize().y() }, element.resize_width });

	return items;
}

float ComponentList::getRowHeight(const ComponentListRow& row) const
{
	int sz = row.elements.size();
	if (sz == 0)
		return 0;
	else if (sz == 1)
		return row.elements[0].component->getSize().y();

	// returns the highest component height found in the row
	float height = 0;

	for (auto& elem : row.elements)
	{
		float h = elem.component->getSize().y();
		if (h > height)
			height = h;
	}

	return height;
}

void ComponentList::updateRows()
{
	std::vector<EsStripRow> rows;
	rows.reserve(mEntries.size());
	for (const auto& entry : mEntries)
		rows.push_back({ getRowHeight(entry.data), entry.data.selectable, entry.data.group });

	es_strip_set_rows(state(), { rows.data(), rows.size() }, mCursor);
}

void ComponentList::updateElementPosition(const ComponentListRow& row, float yOffset)
{
	if (yOffset < 0)
	{
		yOffset = 0;
		for (auto it = mEntries.cbegin(); it != mEntries.cend() && &it->data != &row; it++)
			yOffset += getRowHeight(it->data);
	}

	// assumes updateElementSize has already been called
	const auto items = getMenuItems(row);
	std::vector<std::array<float, 2>> places(items.size());
	es_menu_row_place({ items.data(), items.size() }, false, row.selectable ? TOTAL_HORIZONTAL_PADDING_PX / 2 : 0, yOffset, getRowHeight(row), reinterpret_cast<float(*)[2]>(places.data()));

	for (size_t i = 0; i < places.size(); i++)
		row.elements[i].component->setPosition(places[i][0], places[i][1]);
}

void ComponentList::updateElementSize(const ComponentListRow& row)
{
	// what is left is for the components with resize_width set to true
	const auto items = getMenuItems(row);
	const float width = es_menu_row_share({ items.data(), items.size() }, false, mSize.x() - (row.selectable ? TOTAL_HORIZONTAL_PADDING_PX : 0));

	for (const auto& element : row.elements)
		if (element.resize_width)
			element.component->setSize(width, element.component->getSize().y());
}
