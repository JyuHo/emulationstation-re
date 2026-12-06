#include "components/ComponentList.h"

#define TOTAL_HORIZONTAL_PADDING_PX 20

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

float ComponentList::getTotalRowHeight() const
{
	float height = 0;
	for (auto it = mEntries.cbegin(); it != mEntries.cend(); it++)
		height += getRowHeight(it->data);

	return height;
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
	float rowHeight = getRowHeight(row);

	float x = row.selectable ? TOTAL_HORIZONTAL_PADDING_PX / 2 : 0;
	for (unsigned int i = 0; i < row.elements.size(); i++)
	{
		const auto comp = row.elements.at(i).component;

		// center vertically
		comp->setPosition(x, (rowHeight - comp->getSize().y()) / 2 + yOffset);
		x += comp->getSize().x();
	}
}

void ComponentList::updateElementSize(const ComponentListRow& row)
{
	float width = mSize.x() - (row.selectable ? TOTAL_HORIZONTAL_PADDING_PX : 0);
	std::vector<std::shared_ptr<GuiComponent>> resizeVec;

	for (auto it = row.elements.cbegin(); it != row.elements.cend(); it++)
	{
		if (it->resize_width)
			resizeVec.push_back(it->component);
		else
			width -= it->component->getSize().x();
	}

	// redistribute the "unused" width equally among the components with resize_width set to true
	width = width / resizeVec.size();
	for (auto it = resizeVec.cbegin(); it != resizeVec.cend(); it++)
	{
		(*it)->setSize(width, (*it)->getSize().y());
	}
}
