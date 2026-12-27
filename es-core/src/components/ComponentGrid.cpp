#include "components/ComponentGrid.h"

#include "Settings.h"
#include "LocaleES.h"
#include "ThemeData.h"

using namespace GridFlags;

ComponentGrid::ComponentGrid(Window* window, const Vector2i& gridDimensions)
    : RustComponent(window),
      mGridSize(gridDimensions)
{
	assert(gridDimensions.x() > 0 && gridDimensions.y() > 0);

	mSeparatorColor = ThemeData::getMenuTheme()->Grid.hasSeparatorColor ? ThemeData::getMenuTheme()->Grid.separatorColor : ThemeData::getMenuTheme()->Text.separatorColor;
	mCells.reserve((size_t)gridDimensions.x() * (size_t)gridDimensions.y());

	const int32_t count[] = { gridDimensions.x(), gridDimensions.y() };
	es_table_init(state(), count);
}

void ComponentGrid::textInput(const char* text)
{
	const GridEntry* selectedEntry = getCellAt(getCursor());
	if (cursorValid())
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
	for (size_t i = 0; i < mCells.size(); i++)
		if (mCells[i].component == comp && getCursor() == getCellStart(i))
			return true;

	return false;
}

void ComponentGrid::setCursorTo(const std::shared_ptr<GuiComponent>& comp)
{
	for (size_t i = 0; i < mCells.size(); i++)
	{
		if (mCells[i].component == comp)
		{
			setCursorTo(getCellStart(i));
			return;
		}
	}
}

std::vector<HelpPrompt> ComponentGrid::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	const GridEntry* e = getCellAt(getCursor());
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
