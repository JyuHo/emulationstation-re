#include "components/ComponentGrid.h"

#include "Settings.h"
#include "LocaleES.h"
#include "ThemeData.h"

using namespace GridFlags;

// Layout and sizing for the grid. Rust finds the column widths, the row heights,
// the rectangle of every cell (including multi-cell spans) and the separators.
// Here, the components are placed in these rectangles whenever a size, padding
// or cell changes.
float ComponentGrid::getColWidth(int col)
{
	return es_table_length(state(), ES_TABLE_COLUMN, col);
}

float ComponentGrid::getRowHeight(int row)
{
	return es_table_length(state(), ES_TABLE_ROW, row);
}

void ComponentGrid::setLength(EsTableSide side, int index, const EsLength& length, bool update)
{
	es_table_set_length(state(), side, index, length);
	if (update)
		onSizeChanged();
}

void ComponentGrid::setColWidthPerc(int col, float width, bool update)
{
	assert(width >= 0 && width <= 1);
	setLength(ES_TABLE_COLUMN, col, { width, false }, update);
}

void ComponentGrid::setRowHeightPerc(int row, float height, bool update)
{
	assert(height >= 0 && height <= 1);
	setLength(ES_TABLE_ROW, row, { height, false }, update);
}

void ComponentGrid::setColWidth(int col, float width, bool update)
{
	setLength(ES_TABLE_COLUMN, col, { width, true }, update);
}

void ComponentGrid::setRowHeight(int row, float height, bool update)
{
	setLength(ES_TABLE_ROW, row, { height, true }, update);
}

void ComponentGrid::setEntry(const std::shared_ptr<GuiComponent>& comp, const Vector2i& pos, bool canFocus, bool resize, const Vector2i& size,
    unsigned int border, GridFlags::UpdateType updateType)
{
	assert(pos.x() >= 0 && pos.x() < mGridSize.x() && pos.y() >= 0 && pos.y() < mGridSize.y());
	assert(comp != nullptr);
	assert(comp->getParent() == NULL);

	mCells.push_back({ comp, resize });
	addChild(comp.get());

	const Vector2i before = getCursor();
	const EsCell cell = { { pos.x(), pos.y() }, { size.x(), size.y() }, canFocus };
	if (es_table_add(state(), &cell, border, updateType))
		onCursorMoved(before, pos);

	updateCellComponent(mCells.size() - 1);
	updateSeparators();
}

bool ComponentGrid::removeEntry(const std::shared_ptr<GuiComponent>& comp)
{
	for (size_t i = 0; i < mCells.size(); i++)
	{
		if (mCells[i].component == comp)
		{
			removeChild(comp.get());
			es_table_remove(state(), i);
			mCells.erase(mCells.begin() + static_cast<std::ptrdiff_t>(i));
			return true;
		}
	}

	return false;
}

void ComponentGrid::updateCellComponent(size_t index)
{
	const GridEntry& cell = mCells[index];
	float area[4];
	es_table_area(state(), index, area);
	if (cell.resize)
		cell.component->setSize(Vector2f(area[2], area[3]));

	const bool isPicture = cell.component->getThemeTypeName() == "image";
	const Vector2f origin = cell.component->getOrigin();
	const Vector2f size = cell.component->getSize();
	float place[2];
	es_table_place(area, &size.x(), isPicture ? &origin.x() : nullptr, place);
	cell.component->setPosition(Vector3f(place[0], place[1], 0));
}

void ComponentGrid::updateSeparators()
{
	const bool drawAll = Settings::DebugGrid();
	es_table_update_lines(state(), drawAll ? 0xFFFF00FF : mSeparatorColor, drawAll);
}

void ComponentGrid::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	for (size_t i = 0; i < mCells.size(); i++)
		updateCellComponent(i);

	updateSeparators();
}

const ComponentGrid::GridEntry* ComponentGrid::getCellAt(const Vector2i& pos)
{
	const int cell = es_table_find(state(), pos.x(), pos.y());
	return cell < 0 ? nullptr : &mCells[cell];
}

Vector2i ComponentGrid::getCellStart(size_t cell)
{
	int32_t start[2] = {};
	es_table_start(state(), cell, start);
	return Vector2i(start[0], start[1]);
}
