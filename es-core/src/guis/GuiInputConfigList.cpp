#include "guis/GuiInputConfig.h"

#include "components/ComponentList.h"
#include "components/TextComponent.h"
#include "InputManager.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "utils/StringUtil.h"
#include "utils/VectorEx.h"
#include "LocaleES.h"

// Builds the scrollable list of inputs to configure and wires each row's input
// handler. The handler distinguishes "select row" from "capture input" and keeps
// alternate axis events so a trigger reported as a button and an axis is mapped
// consistently. Row labels are refreshed through the mappers in the main file.
void GuiInputConfig::setupInputList()
{
	auto theme = ThemeData::getMenuTheme();   // NOLINT
	mList = std::make_shared<ComponentList>(mWindow);
	mGrid.setEntry(mList, Vector2i(0, 5), true, true);
	for (int i = 0; i < (int)GUI_INPUT_CONFIG_LIST.size(); i++)
	{
		ComponentListRow row;

		// icon
		auto icon = std::make_shared<ImageComponent>(mWindow);
		icon->setIsLinear(true);
		icon->setImage(GUI_INPUT_CONFIG_LIST[i].icon);
		icon->setColorShift(theme->Text.color);
		icon->setResize(0, Font::get(FONT_SIZE_MEDIUM)->getLetterHeight() * 1.25f);
		row.addElement(icon, false);

		// spacer between icon and text
		auto spacer = std::make_shared<GuiComponent>(mWindow);
		spacer->setSize(16, 0);
		row.addElement(spacer, false);

		auto text = std::make_shared<TextComponent>(mWindow, pgettext("joystick", Utils::String::toUpper(GUI_INPUT_CONFIG_LIST[i].dispName).c_str()), theme->Text.font, theme->Text.color);
		row.addElement(text, true);

		auto mapping = std::make_shared<TextComponent>(mWindow, _("-NOT DEFINED-"), theme->Text.font, theme->TextSmall.color, ALIGN_RIGHT);
		setNotDefined(mapping);   // overrides text and color set above
		row.addElement(mapping, true);
		mMappings.push_back(mapping);

		row.input_handler = [this, i, mapping](InputConfig* config, Input input) -> bool
		{
			// ignore input not from our target device
			if (config != mTargetConfig)
				return false;

			// if we're not configuring, start configuring when A is pressed
			if (!mConfiguringRow)
			{
				if (config->isMappedTo(BUTTON_OK, input) && input.value)
				{
					mList->stopScrolling();
					mConfiguringRow = true;
					setPress(mapping);
					return true;
				}

				// we're not configuring and they didn't press A to start, so ignore this
				return false;
			}

			if (mHoldingInput)
				mAllInputs.push_back(input);

			// filter for input quirks specific to Sony DualShock 3
			if (filterTrigger(input, config))
				return false;

			// we are configuring, the button is unpressed or the axis is relaxed
			if (input.value != 0)
			{
				// input down
				// if we're already holding something, ignore this, otherwise plan to map this input
				if (mHoldingInput)
					return true;

				mHoldingInput = true;
				mHeldInput = input;
				mHeldTime = 0;
				mHeldInputId = i;

				mAllInputs.clear();
				mAllInputs.push_back(input);

				return true;
			}
			else
			{
				// input up
				// make sure we were holding something and we let go of what we were previously holding
				if (!mHoldingInput || mHeldInput.device != input.device || mHeldInput.id != input.id || mHeldInput.type != input.type)
					return true;

				mHoldingInput = false;

				if (mHeldInput.type == InputType::TYPE_BUTTON)
				{
					auto altAxis = mAllInputs.where([&](auto x)
					    { return x.device == mHeldInput.device && x.type == InputType::TYPE_AXIS; });
					if (altAxis.size() >= 2)
					{
						auto groups = altAxis.groupBy([](auto x)
						    { return x.id; });
						if (groups.size() == 1)
							mHeldInput = altAxis[0];
					}
				}

				if (assign(mHeldInput, i))
					rowDone();   // if successful, move cursor/stop configuring - if not, we'll just try again

				mAllInputs.clear();
				return true;
			}
		};

		mList->addRow(row);
	}

	// only show "HOLD TO SKIP" if this input is skippable
	mList->setCursorChangedCallback([this](CursorState /*state*/)
	    {
		bool skippable = GUI_INPUT_CONFIG_LIST[mList->getCursorId()].skippable;
		mSubtitle2->setOpacity(skippable * 255); });
}
