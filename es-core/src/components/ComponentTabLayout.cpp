#include "components/ComponentTab.h"

#include "components/TextComponent.h"
#include "Window.h"
#include "LocaleES.h"

float ComponentTab::getTabWidth(const ComponentTabItem& row) const
{
	float width = 0;

	for (unsigned int i = 0; i < row.elements.size(); i++)
		if (row.elements.at(i).component->getSize().x() > width)
			width = row.elements.at(i).component->getSize().x();

	return width;
}

float ComponentTab::getTotalTabWidth() const
{
	float width = 0;

	for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
		width += getTabWidth(it->data);

	return width;
}

void ComponentTab::updateElementPosition(const ComponentTabItem& row)
{
	float xOffset = 0;

	for (auto it = mEntries.cbegin(); it != mEntries.cend() && &it->data != &row; it++)
		xOffset += getTabWidth(it->data);

	// assumes updateElementSize has already been called
	float colWidth = getTabWidth(row);

	float y = 0.0f;
	for (unsigned int i = 0; i < row.elements.size(); i++)
	{
		const auto comp = row.elements.at(i).component;

		// center vertically
		comp->setPosition((colWidth - comp->getSize().x()) / 2 + xOffset, y);
		y += comp->getSize().y();
	}
}

void ComponentTab::updateElementSize(const ComponentTabItem& row)
{
	float height = mSize.y();
	std::vector<std::shared_ptr<GuiComponent>> resizeVec;

	for (auto it = row.elements.cbegin(); it != row.elements.cend(); it++)
	{
		if (it->resize_height)
			resizeVec.push_back(it->component);
		else
			height -= it->component->getSize().y();
	}

	// redistribute the "unused" width equally among the components with resize_width set to true
	height = height / resizeVec.size();
	for (auto item : resizeVec)                       // NOLINT
		item->setSize(item->getSize().x(), height);   // + 2 * PADDING_PX
}
