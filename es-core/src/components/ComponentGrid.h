#pragma once
#ifndef ES_CORE_COMPONENTS_COMPONENT_GRID_H
#define ES_CORE_COMPONENTS_COMPONENT_GRID_H

#include "math/Vector2i.h"
#include "renderers/Renderer.h"
#include "GuiComponent.h"
#include "es_rust_table.h"

namespace GridFlags
{
	enum UpdateType
	{
		UPDATE_ALWAYS,
		UPDATE_WHEN_SELECTED,
		UPDATE_NEVER
	};

	enum Border : unsigned int
	{
		BORDER_NONE = 0,

		BORDER_TOP = 1,
		BORDER_BOTTOM = 2,
		BORDER_LEFT = 4,
		BORDER_RIGHT = 8
	};
};   // namespace GridFlags

// Used to arrange a bunch of components in a spreadsheet-esque grid.
//
// Cells can span several rows/columns and either stretch with their cell or keep
// the size they compute. Widths and heights are stored either as pixels or as a
// fraction of the available space; separators are generated from the border
// flags when the layout changes.
class ComponentGrid : public GuiComponent
{
  public:
	ComponentGrid(Window* window, const Vector2i& gridDimensions);

	bool removeEntry(const std::shared_ptr<GuiComponent>& comp);

	void setEntry(const std::shared_ptr<GuiComponent>& comp, const Vector2i& pos, bool canFocus, bool resize = true,
	    const Vector2i& size = Vector2i(1, 1), unsigned int border = GridFlags::BORDER_NONE, GridFlags::UpdateType updateType = GridFlags::UPDATE_ALWAYS);

	void textInput(const char* text) override;
	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	void onSizeChanged() override;

	void resetCursor();
	bool cursorValid();

	float getColWidth(int col);
	float getRowHeight(int row);

	void setColWidthPerc(int col, float width, bool update = true);     // if update is false, will not call an onSizeChanged() which triggers a (potentially costly) repositioning + resizing of every element
	void setRowHeightPerc(int row, float height, bool update = true);   // if update is false, will not call an onSizeChanged() which triggers a (potentially costly) repositioning + resizing of every element

	void setColWidth(int col, float width, bool update = true);     // if update is false, will not call an onSizeChanged() which triggers a (potentially costly) repositioning + resizing of every element
	void setRowHeight(int row, float height, bool update = true);   // if update is false, will not call an onSizeChanged() which triggers a (potentially costly) repositioning + resizing of every element

	Vector2i getCursor();
	bool moveCursor(Vector2i dir);
	void setCursorTo(Vector2i pos);
	void setCursorTo(const std::shared_ptr<GuiComponent>& comp);
	bool isCursorTo(const std::shared_ptr<GuiComponent>& comp);

	inline std::shared_ptr<GuiComponent> getSelectedComponent()
	{
		const GridEntry* e = getCellAt(mCursor);
		if (e)
			return e->component;
		else
			return nullptr;
	}

	void onFocusLost() override;
	void onFocusGained() override;

	std::vector<HelpPrompt> getHelpPrompts() override;

	void setSeparatorColor(unsigned int separatorColor)
	{
		mSeparatorColor = separatorColor;
		updateSeparators();
	}
	inline void setUnhandledInputCallback(const std::function<bool(InputConfig* config, Input input)>& func)
	{
		mUnhandledInputCallback = func;
	}

	Vector2i getGridSize()
	{
		return mGridSize;
	}

  private:
	class GridEntry
	{
	  public:
		std::shared_ptr<GuiComponent> component;
		bool resize;
		GridFlags::UpdateType updateType;
		unsigned int border;
	};

	std::vector<EsLength> mRowHeights;
	std::vector<EsLength> mColWidths;

	std::vector<Renderer::Vertex> mLines;

	unsigned int mSeparatorColor;

	// Update position & size
	void updateCellComponent(size_t cell);
	void getCellArea(size_t cell, float area[4]) const;
	void updateSeparators();

	const GridEntry* getCellAt(int x, int y) const;
	inline const GridEntry* getCellAt(const Vector2i& pos) const
	{
		return getCellAt(pos.x(), pos.y());
	}

	Vector2i mGridSize;

	std::vector<GridEntry> mCells;
	std::vector<EsCell> mPlaces;   // of mCells

	void onCursorMoved(Vector2i from, Vector2i to);
	Vector2i mCursor;

	std::function<bool(InputConfig* config, Input input)> mUnhandledInputCallback;
};

#endif   // ES_CORE_COMPONENTS_COMPONENT_GRID_H
