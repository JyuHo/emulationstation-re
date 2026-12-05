#include "guis/GuiTextEditPopupKeyboard.h"

void GuiTextEditPopupKeyboard::toggleKeyState(bool& state, std::shared_ptr<ButtonComponent>& button)
{
	state = !state;

	if (state)
	{
		button->setRenderNonFocusedBackground(true);
		button->setColorShift(0xFF0000FF);
	}
	else
	{
		button->setRenderNonFocusedBackground(false);
		button->removeColorShift();
	}

	updateKeyboardButtons();
}

void GuiTextEditPopupKeyboard::updateKeyboardButtons()
{
	for (auto& kb : keyboardButtons)
	{
		const std::string& text = (mAlt && mShift) ? kb.altedShiftedKey
		    : (mAlt)                               ? kb.altedKey
		    : (mShift)                             ? kb.shiftedKey
		                                           : kb.key;

		auto sz = kb.button->getSize();
		kb.button->setText(text, text, false);
		kb.button->setSize(sz);
	}
}

// Shifts the keys when user hits the shift button.
void GuiTextEditPopupKeyboard::shiftKeys()
{
	toggleKeyState(mShift, mShiftButton);
}

void GuiTextEditPopupKeyboard::altKeys()
{
	if (mShift)
		toggleKeyState(mShift, mShiftButton);

	toggleKeyState(mAlt, mAltButton);
}
