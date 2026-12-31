#include "components/ComponentList.h"

#include "es_rust.h"
#include "es_rust_core_components_a.h"

#include <array>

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
	std::vector<float> heights;
	heights.reserve(row.elements.size());
	for (const auto& element : row.elements)
		heights.push_back(element.component->getSize().y());

	return es_components_list_row_height({ heights.data(), heights.size() });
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
		std::vector<float> heights;
		for (auto it = mEntries.cbegin(); it != mEntries.cend() && &it->data != &row; it++)
			heights.push_back(getRowHeight(it->data));
		yOffset = es_components_sum_numbers({ heights.data(), heights.size() });
	}

	// assumes updateElementSize has already been called
	const auto items = getMenuItems(row);
	std::vector<std::array<float, 2>> places(items.size());
	es_menu_row_place({ items.data(), items.size() }, false, es_components_list_row_inset(row.selectable), yOffset, getRowHeight(row),
	    reinterpret_cast<float(*)[2]>(places.data()));

	for (size_t i = 0; i < places.size(); i++)
		row.elements[i].component->setPosition(places[i][0], places[i][1]);
}

void ComponentList::updateElementSize(const ComponentListRow& row)
{
	// what is left is for the components with resize_width set to true
	const auto items = getMenuItems(row);
	const float width = es_menu_row_share({ items.data(), items.size() }, false, es_components_list_row_room(mSize.x(), row.selectable));

	for (const auto& element : row.elements)
		if (element.resize_width)
			element.component->setSize(width, element.component->getSize().y());
}
