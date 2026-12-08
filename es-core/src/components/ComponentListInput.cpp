#include "components/ComponentList.h"

#include "InputManager.h"
#include "renderers/Renderer.h"

bool ComponentList::input(InputConfig* config, Input input)
{
	if (mReadOnly || size() == 0)
		return false;

	// give it to the current row's input handler
	if (mEntries.at(mCursor).data.input_handler)
	{
		if (mEntries.at(mCursor).data.input_handler(config, input))
			return true;
	}
	else
	{
		// no input handler assigned, do the default, which is to give it to the rightmost element in the row
		auto& row = mEntries.at(mCursor).data;
		if (row.elements.size())
		{
			if (EsLocale::isRTL())
			{
				if (row.elements.front().component->input(config, input))
					return true;
			}
			else
			{
				if (row.elements.back().component->input(config, input))
					return true;
			}
		}
	}

	// input handler didn't consume the input - try to scroll
	if (config->isMappedLike("up", input))
	{
		return listInput(input.value != 0 ? -1 : 0);
	}
	else if (config->isMappedLike("down", input))
	{
		return listInput(input.value != 0 ? 1 : 0);
	}
	else if (config->isMappedTo("pageup", input))
	{
		return listInput(input.value != 0 ? -6 : 0);
	}
	else if (config->isMappedTo("pagedown", input))
	{
		return listInput(input.value != 0 ? 6 : 0);
	}

	return false;
}

bool ComponentList::onMouseWheel(int delta)
{
	int newCursor = mCursor - delta;

	if (newCursor < 0)
		newCursor = 0;

	if (newCursor >= (int)mEntries.size())
		newCursor = mEntries.size() - 1;

	while (newCursor >= 0 && newCursor < (int)mEntries.size() && !mEntries[newCursor].data.selectable)
		newCursor += delta > 0 ? -1 : 1;

	if (newCursor >= 0 && newCursor < (int)mEntries.size() && newCursor != mCursor)
	{
		mCursor = newCursor;
		onCursorChanged(CURSOR_STOPPED);
	}

	return true;
}
