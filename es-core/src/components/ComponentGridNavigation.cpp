#include "components/ComponentGrid.h"

#include "Settings.h"
#include "LocaleES.h"
#include "ThemeData.h"

using namespace GridFlags;

// Cursor movement and focus handling: directional search skips cells that cannot
// focus, wraps nothing, and reports success so input() can forward unhandled
// directions to the optional callback. setCursorTo() keeps the cached cursor and
// the entry's focus state in sync.
bool ComponentGrid::input(InputConfig* config, Input input)
{
	const GridEntry* cursorEntry = getCellAt(getCursor());
	if (cursorEntry && cursorEntry->component->input(config, input))
		return true;

	if (!input.value)
		return false;

	bool result = false;

	if (config->isMappedLike("down", input))
		result = moveCursor(Vector2i(0, 1));
	if (config->isMappedLike("up", input))
		result = moveCursor(Vector2i(0, -1));
	if (config->isMappedLike("left", input))
		result = moveCursor(Vector2i(-1, 0));
	if (config->isMappedLike("right", input))
		result = moveCursor(Vector2i(1, 0));

	if (!result && mUnhandledInputCallback)
		return mUnhandledInputCallback(config, input);

	return result;
}

void ComponentGrid::resetCursor()
{
	int32_t place[2];
	if (es_table_next(state(), nullptr, place))
		setCursorTo(Vector2i(place[0], place[1]));
}

Vector2i ComponentGrid::getCursor()
{
	int32_t cursor[2];
	es_table_cursor(state(), cursor);
	return Vector2i(cursor[0], cursor[1]);
}

bool ComponentGrid::moveCursor(Vector2i dir)
{
	assert(dir.x() || dir.y());

	const int32_t by[] = { dir.x(), dir.y() };
	int32_t place[2];
	if (!es_table_next(state(), by, place))
		return false;

	setCursorTo(Vector2i(place[0], place[1]));
	return true;
}

void ComponentGrid::setCursorTo(Vector2i pos)
{
	assert(pos.x() >= 0 && pos.x() < mGridSize.x() && pos.y() >= 0 && pos.y() < mGridSize.y());

	const Vector2i origCursor = getCursor();
	const int32_t place[] = { pos.x(), pos.y() };
	es_table_set_cursor(state(), place);

	onCursorMoved(origCursor, pos);
}

void ComponentGrid::onFocusLost()
{
	const GridEntry* cursorEntry = getCellAt(getCursor());
	if (cursorEntry)
		cursorEntry->component->onFocusLost();
}

void ComponentGrid::onFocusGained()
{
	const GridEntry* cursorEntry = getCellAt(getCursor());
	if (cursorEntry)
		cursorEntry->component->onFocusGained();
}

bool ComponentGrid::cursorValid()
{
	return es_table_is_on_cell(state());
}

void ComponentGrid::update(int deltaTime)
{
	// update ALL THE THINGS
	for (size_t i = 0; i < mCells.size(); i++)
		if (es_table_is_updated(state(), i))
			mCells[i].component->update(deltaTime);
}
