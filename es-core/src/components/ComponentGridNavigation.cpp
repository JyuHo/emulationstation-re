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
	if (!mCells.size())
		return;

	for (auto it = mCells.cbegin(); it != mCells.cend(); it++)
	{
		if (it->canFocus)
		{
			Vector2i origCursor = mCursor;
			mCursor = it->pos;
			onCursorMoved(origCursor, mCursor);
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

	const Vector2i origCursor = mCursor;

	const GridEntry* currentCursorEntry = getCellAt(mCursor);

	Vector2i searchAxis(dir.x() == 0, dir.y() == 0);

	while (mCursor.x() >= 0 && mCursor.y() >= 0 && mCursor.x() < mGridSize.x() && mCursor.y() < mGridSize.y())
	{
		mCursor = mCursor + dir;

		Vector2i curDirPos = mCursor;

		const GridEntry* cursorEntry;
		// spread out on search axis+
		while (mCursor.x() < mGridSize.x() && mCursor.y() < mGridSize.y() && mCursor.x() >= 0 && mCursor.y() >= 0)
		{
			cursorEntry = getCellAt(mCursor);
			if (cursorEntry && cursorEntry->canFocus && cursorEntry != currentCursorEntry)
			{
				onCursorMoved(origCursor, mCursor);
				return true;
			}

			mCursor += dir;
		}
		mCursor = curDirPos;
	}

	// failed to find another focusable element in this direction
	mCursor = origCursor;
	return false;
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
	const GridEntry* e = getCellAt(mCursor);
	return (e != NULL && e->canFocus);   // NOLINT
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
