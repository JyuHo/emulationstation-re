#include "components/ComponentGrid.h"

#include "Settings.h"
#include "LocaleES.h"
#include "ThemeData.h"

using namespace GridFlags;

// Layout and sizing for the grid: converts stored pixel/percentage sizes into
// column widths and row heights, places every cell (including multi-cell spans)
// and regenerates the separator vertices. These helpers are called whenever a
// size, padding or cell changes, and stay separate from navigation state so the
// cursor logic in ComponentGridNavigation.cpp does not need to know how a cell
// got its rectangle.
float ComponentGrid::getColWidth(int col)
{
	return es_table_length({ mColWidths.data(), mColWidths.size() }, mSize.x(), col);
}

float ComponentGrid::getRowHeight(int row)
{
	return es_table_length({ mRowHeights.data(), mRowHeights.size() }, mSize.y(), row);
}

void ComponentGrid::setColWidthPerc(int col, float width, bool update)
{
	assert(width >= 0 && width <= 1);
	assert(col >= 0 && col < mGridSize.x());

	mColWidths[col] = { width, false };

	if (update)
		onSizeChanged();
}

void ComponentGrid::setRowHeightPerc(int row, float height, bool update)
{
	assert(height >= 0 && height <= 1);
	assert(row >= 0 && row < mGridSize.y());

	mRowHeights[row] = { height, false };

	if (update)
		onSizeChanged();
}

void ComponentGrid::setColWidth(int col, float width, bool update)
{
	//	assert(width >= 0 && width <= 1);
	assert(col >= 0 && col < mGridSize.x());

	mColWidths[col] = { width, true };

	if (update)
		onSizeChanged();
}

void ComponentGrid::setRowHeight(int row, float height, bool update)
{
	//	assert(height >= 0 && height <= 1);
	assert(row >= 0 && row < mGridSize.y());

	mRowHeights[row] = { height, true };

	if (update)
		onSizeChanged();
}

void ComponentGrid::setEntry(const std::shared_ptr<GuiComponent>& comp, const Vector2i& pos, bool canFocus, bool resize, const Vector2i& size,
    unsigned int border, GridFlags::UpdateType updateType)
{
	assert(pos.x() >= 0 && pos.x() < mGridSize.x() && pos.y() >= 0 && pos.y() < mGridSize.y());
	assert(comp != nullptr);
	assert(comp->getParent() == NULL);

	mCells.push_back({ comp, resize, updateType, border });
	mPlaces.push_back({ { pos.x(), pos.y() }, { size.x(), size.y() }, canFocus });

	addChild(comp.get());

	if (!cursorValid() && canFocus)
	{
		auto origCursor = mCursor;
		mCursor = pos;
		onCursorMoved(origCursor, mCursor);
	}

	updateCellComponent(mCells.size() - 1);
	updateSeparators();
}

bool ComponentGrid::removeEntry(const std::shared_ptr<GuiComponent>& comp)
{
	for (auto it = mCells.cbegin(); it != mCells.cend(); it++)
	{
		if (it->component == comp)
		{
			removeChild(comp.get());
			mPlaces.erase(mPlaces.begin() + (it - mCells.cbegin()));
			mCells.erase(it);
			return true;
		}
	}

	return false;
}

void ComponentGrid::getCellArea(size_t cell, float area[4]) const
{
	const float size[] = { mSize.x(), mSize.y() };
	es_table_area(&mPlaces[cell], { mColWidths.data(), mColWidths.size() }, { mRowHeights.data(), mRowHeights.size() }, size, area);
}

void ComponentGrid::updateCellComponent(size_t index)
{
	const GridEntry& cell = mCells[index];
	float area[4];
	getCellArea(index, area);

	const Vector2f size(area[2], area[3]);
	if (cell.resize)
		cell.component->setSize(size);

	// center component
	Vector3f pos(area[0], area[1], 0);
	if (cell.component->getThemeTypeName() == "image")
	{
		pos[0] = pos.x() + size.x() * cell.component->getOrigin().x();
		pos[1] = pos.y() + size.y() * cell.component->getOrigin().y();
	}
	else
	{
		pos[0] = pos.x() + (size.x() - cell.component->getSize().x()) / 2;
		pos[1] = pos.y() + (size.y() - cell.component->getSize().y()) / 2;
	}

	cell.component->setPosition(pos);
}

void ComponentGrid::updateSeparators()
{
	mLines.clear();

	unsigned int color = Renderer::convertColor(mSeparatorColor);

	bool drawAll = Settings::DebugGrid();
	if (drawAll)
		color = 0xFF00FFFF;

	for (size_t i = 0; i < mCells.size(); i++)
	{
		float area[4];
		float lines[4][4];
		getCellArea(i, area);
		const int count = es_table_borders(area, drawAll ? 0xF : mCells[i].border, lines);
		for (int line = 0; line < count; line++)
		{
			mLines.push_back({ { lines[line][0], lines[line][1] }, { 0.0f, 0.0f }, color });
			mLines.push_back({ { lines[line][2], lines[line][3] }, { 0.0f, 0.0f }, color });
		}
	}
}

void ComponentGrid::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	for (size_t i = 0; i < mCells.size(); i++)
		updateCellComponent(i);

	updateSeparators();
}

const ComponentGrid::GridEntry* ComponentGrid::getCellAt(int x, int y) const
{
	assert(x >= 0 && x < mGridSize.x() && y >= 0 && y < mGridSize.y());

	const int cell = es_table_find({ mPlaces.data(), mPlaces.size() }, x, y);
	return cell < 0 ? nullptr : &mCells[cell];
}
