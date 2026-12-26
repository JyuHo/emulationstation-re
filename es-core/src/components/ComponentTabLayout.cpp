#include "components/ComponentTab.h"

#include "components/TextComponent.h"
#include "Window.h"
#include "LocaleES.h"
#include "es_rust.h"

#include <array>

static std::vector<EsMenuItem> getMenuItems(const ComponentTabItem& row)
{
	std::vector<EsMenuItem> items;
	items.reserve(row.elements.size());
	for (const auto& element : row.elements)
		items.push_back({ { element.component->getSize().x(), element.component->getSize().y() }, element.resize_height });

	return items;
}

float ComponentTab::getTabWidth(const ComponentTabItem& row) const
{
	float width = 0;

	for (unsigned int i = 0; i < row.elements.size(); i++)
		if (row.elements.at(i).component->getSize().x() > width)
			width = row.elements.at(i).component->getSize().x();

	return width;
}

void ComponentTab::updateTabs()
{
	std::vector<EsStripRow> tabs;
	tabs.reserve(mEntries.size());
	for (const auto& entry : mEntries)
		tabs.push_back({ getTabWidth(entry.data), true, false });

	es_strip_set_rows(state(), { tabs.data(), tabs.size() }, mCursor);
}

void ComponentTab::updateElementPosition(const ComponentTabItem& row)
{
	float xOffset = 0;

	for (auto it = mEntries.cbegin(); it != mEntries.cend() && &it->data != &row; it++)
		xOffset += getTabWidth(it->data);

	// assumes updateElementSize has already been called
	const auto items = getMenuItems(row);
	std::vector<std::array<float, 2>> places(items.size());
	es_menu_row_place({ items.data(), items.size() }, true, 0.0f, xOffset, getTabWidth(row), reinterpret_cast<float(*)[2]>(places.data()));

	for (size_t i = 0; i < places.size(); i++)
		row.elements[i].component->setPosition(places[i][0], places[i][1]);
}

void ComponentTab::updateElementSize(const ComponentTabItem& row)
{
	// what is left is for the components with resize_height set to true
	const auto items = getMenuItems(row);
	const float height = es_menu_row_share({ items.data(), items.size() }, true, mSize.y());

	for (const auto& element : row.elements)
		if (element.resize_height)
			element.component->setSize(element.component->getSize().x(), height);
}
