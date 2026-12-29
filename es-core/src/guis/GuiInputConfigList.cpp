#include "guis/GuiInputConfig.h"

#include "components/ComponentList.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "InputManager.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "utils/StringUtil.h"
#include "utils/VectorEx.h"
#include "LocaleES.h"

// Builds the scrollable list of inputs to configure and wires each row's input
// handler. The capture rules live in Rust: rust/es-utils/src/input_config.rs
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
		row.addElement(mapping, true);
		mMappings.push_back(mapping);

		row.input_handler = [this, i](InputConfig* config, Input input) -> bool
		{
			return handleRowInput(i, config, input);
		};

		mList->addRow(row);
	}

	// only show "HOLD TO SKIP" if this input is skippable
	mList->setCursorChangedCallback([this](CursorState /*state*/)
	    {
		bool skippable = GUI_INPUT_CONFIG_LIST[mList->getCursorId()].skippable;
		mSubtitle2->setOpacity(skippable * 255); });
}
