#include "components/DateTimeEditComponent.h"

#include "resources/Font.h"
#include "utils/StringUtil.h"

// Keyboard/gamepad editing for the date field. Up/down changes the component
// selected by mEditIndex, left/right moves the selection, OK toggles editing and
// BACK restores the value from before the edit. Relative display mode is
// read-only, so OK there leaves the field untouched. When editing starts on an
// unset value it is initialised to now; month/year changes are clamped so the
// day stays valid (for example 31 -> 28 when moving to February).
bool DateTimeEditComponent::input(InputConfig* config, Input input)
{
	if (input.value == 0)
		return false;

	if (config->isMappedTo(BUTTON_OK, input))
	{
		if (mDisplayMode != DISP_RELATIVE_TO_NOW)   // don't allow editing for relative times
			mEditing = !mEditing;

		if (mEditing)
		{
			// started editing
			mTimeBeforeEdit = mTime;

			// initialize to now if unset
			if (mTime.getTime() == Utils::Time::NOT_A_DATE_TIME)
			{
				mTime = Utils::Time::now();
				updateTextCache();
			}
		}

		return true;
	}

	if (mEditing)
	{
		if (config->isMappedTo(BUTTON_BACK, input))
		{
			mEditing = false;
			mTime = mTimeBeforeEdit;
			updateTextCache();
			return true;
		}

		int incDir = 0;
		if (config->isMappedLike("up", input) || config->isMappedTo("pageup", input))
			incDir = 1;
		else if (config->isMappedLike("down", input) || config->isMappedTo("pagedown", input))
			incDir = -1;

		if (incDir != 0)
		{
			tm new_tm = mTime;

			if (mEditIndex == mMonthIndex)
			{
				new_tm.tm_mon += incDir;

				if (new_tm.tm_mon > 11)
					new_tm.tm_mon = 0;
				else if (new_tm.tm_mon < 0)
					new_tm.tm_mon = 11;
			}
			else if (mEditIndex == mDayIndex)
			{
				const int days_in_month = Utils::Time::daysInMonth(new_tm.tm_year + 1900, new_tm.tm_mon + 1);
				new_tm.tm_mday += incDir;

				if (new_tm.tm_mday > days_in_month)
					new_tm.tm_mday = 1;
				else if (new_tm.tm_mday < 1)
					new_tm.tm_mday = days_in_month;
			}
			else if (mEditIndex == mYearIndex)
			{
				new_tm.tm_year += incDir;

				if (new_tm.tm_year < 0)
					new_tm.tm_year = 0;
			}

			// validate day
			const int days_in_month = Utils::Time::daysInMonth(new_tm.tm_year + 1900, new_tm.tm_mon + 1);
			if (new_tm.tm_mday > days_in_month)
				new_tm.tm_mday = days_in_month;

			mTime = new_tm;

			updateTextCache();
			return true;
		}

		if (config->isMappedLike("right", input))
		{
			mEditIndex++;
			if (mEditIndex >= (int)mCursorBoxes.size())
				mEditIndex--;

			return true;
		}

		if (config->isMappedLike("left", input))
		{
			mEditIndex--;
			if (mEditIndex < 0)
				mEditIndex++;

			return true;
		}
	}

	return GuiComponent::input(config, input);
}
