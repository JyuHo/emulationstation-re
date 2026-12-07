#include "components/ComponentGrid.h"

#include "Settings.h"
#include "LocaleES.h"
#include "ThemeData.h"

using namespace GridFlags;

ComponentGrid::ComponentGrid(Window* window, const Vector2i& gridDimensions)
    : GuiComponent(window),
      mGridSize(gridDimensions), mCursor(0, 0)
{
	assert(gridDimensions.x() > 0 && gridDimensions.y() > 0);

	mSeparatorColor = ThemeData::getMenuTheme()->Grid.hasSeparatorColor ? ThemeData::getMenuTheme()->Grid.separatorColor : ThemeData::getMenuTheme()->Text.separatorColor;
	mCells.reserve((size_t)gridDimensions.x() * (size_t)gridDimensions.y());

	for (int x = 0; x < gridDimensions.x(); x++)
		mColWidths.push_back(new GridSizeInfo());

	for (int y = 0; y < gridDimensions.y(); y++)
		mRowHeights.push_back(new GridSizeInfo());
}

ComponentGrid::~ComponentGrid()
{
	for (auto ptr : mRowHeights)
		delete ptr;

	for (auto ptr : mColWidths)
		delete ptr;
}

void ComponentGrid::render(const Transform4x4f& parentTrans)
{
	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	renderChildren(trans);

	// draw cell separators
	if (mLines.size())
	{
		Renderer::setMatrix(trans);
		Renderer::bindTexture(0);
		Renderer::drawLines(&mLines[0], mLines.size());
	}
}

void ComponentGrid::textInput(const char* text)
{
	const GridEntry* selectedEntry = getCellAt(mCursor);
	if (selectedEntry != NULL && selectedEntry->canFocus)   // NOLINT
		selectedEntry->component->textInput(text);
}

void ComponentGrid::onCursorMoved(Vector2i from, Vector2i to)
{
	const GridEntry* cell = getCellAt(from);
	if (cell)
		cell->component->onFocusLost();

	cell = getCellAt(to);
	if (cell)
		cell->component->onFocusGained();

	updateHelpPrompts();
}

bool ComponentGrid::isCursorTo(const std::shared_ptr<GuiComponent>& comp)
{
	for (auto it = mCells.cbegin(); it != mCells.cend(); it++)
		if (it->component == comp && mCursor == it->pos)
			return true;

	return false;
}

void ComponentGrid::setCursorTo(const std::shared_ptr<GuiComponent>& comp)
{
	for (auto it = mCells.cbegin(); it != mCells.cend(); it++)
	{
		if (it->component == comp)
		{
			Vector2i oldCursor = mCursor;
			mCursor = it->pos;
			onCursorMoved(oldCursor, mCursor);
			return;
		}
	}
}

std::vector<HelpPrompt> ComponentGrid::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	const GridEntry* e = getCellAt(mCursor);
	if (e)
		prompts = e->component->getHelpPrompts();

	bool canScrollVert = mGridSize.y() > 1;
	bool canScrollHoriz = mGridSize.x() > 1;
	for (auto it = prompts.cbegin(); it != prompts.cend(); it++)
	{
		if (it->first == "up/down/left/right")
		{
			canScrollHoriz = false;
			canScrollVert = false;
			break;
		}
		else if (it->first == "up/down")
		{
			canScrollVert = false;
		}
		else if (it->first == "left/right")
		{
			canScrollHoriz = false;
		}
	}

	if (canScrollHoriz && canScrollVert)
		prompts.push_back(HelpPrompt("up/down/left/right", _("CHOOSE")));
	else if (canScrollHoriz)
		prompts.push_back(HelpPrompt("left/right", _("CHOOSE")));
	else if (canScrollVert)
		prompts.push_back(HelpPrompt("up/down", _("CHOOSE")));

	return prompts;
}
