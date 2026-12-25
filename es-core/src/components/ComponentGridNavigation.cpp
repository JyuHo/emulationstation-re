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
	const GridEntry* cursorEntry = getCellAt(mCursor);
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
	for (const auto& place : mPlaces)
	{
		if (place.canFocus)
		{
			setCursorTo(Vector2i(place.start[0], place.start[1]));
			break;
		}
	}
}

Vector2i ComponentGrid::getCursor()
{
	return mCursor;
}

bool ComponentGrid::moveCursor(Vector2i dir)
{
	assert(dir.x() || dir.y());

	const int32_t table[] = { mGridSize.x(), mGridSize.y() };
	const int32_t by[] = { dir.x(), dir.y() };
	int32_t cursor[] = { mCursor.x(), mCursor.y() };
	if (!es_table_go({ mPlaces.data(), mPlaces.size() }, table, by, cursor))
		return false;

	setCursorTo(Vector2i(cursor[0], cursor[1]));
	return true;
}

void ComponentGrid::setCursorTo(Vector2i pos)
{
	assert(pos.x() >= 0 && pos.x() < mGridSize.x() && pos.y() >= 0 && pos.y() < mGridSize.y());

	const Vector2i origCursor = mCursor;
	mCursor = pos;

	onCursorMoved(origCursor, pos);
}

void ComponentGrid::onFocusLost()
{
	const GridEntry* cursorEntry = getCellAt(mCursor);
	if (cursorEntry)
		cursorEntry->component->onFocusLost();
}

void ComponentGrid::onFocusGained()
{
	const GridEntry* cursorEntry = getCellAt(mCursor);
	if (cursorEntry)
		cursorEntry->component->onFocusGained();
}

bool ComponentGrid::cursorValid()
{
	const int cell = es_table_find({ mPlaces.data(), mPlaces.size() }, mCursor.x(), mCursor.y());
	return cell >= 0 && mPlaces[cell].canFocus;
}

void ComponentGrid::update(int deltaTime)
{
	// update ALL THE THINGS
	const GridEntry* cursorEntry = getCellAt(mCursor);
	for (auto it = mCells.cbegin(); it != mCells.cend(); it++)
	{
		if (it->updateType == UPDATE_ALWAYS || (it->updateType == UPDATE_WHEN_SELECTED && cursorEntry == &(*it)))
			it->component->update(deltaTime);
	}
}
