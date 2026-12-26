#include "components/ComponentList.h"

#include "InputManager.h"
#include "renderers/Renderer.h"

bool ComponentList::input(InputConfig* config, Input input)
{
	if (es_strip_is_read_only(state()) || size() == 0)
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
	updateRows();
	const int cursor = es_strip_wheel(state(), delta);
	if (cursor >= 0)
	{
		mCursor = cursor;
		onCursorChanged(CURSOR_STOPPED);
	}

	return true;
}
