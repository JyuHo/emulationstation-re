#include "guis/GuiTextEditPopupKeyboard.h"
#include "LocaleES.h"
#include "utils/StringUtil.h"

// Builds the button and its callback. The callback applies the action at once,
// like a physical keyboard, and keeps the text field editing state balanced.
std::shared_ptr<ButtonComponent> GuiTextEditPopupKeyboard::makeButton(const std::string& key, const std::string& shiftedKey, const std::string& altedKey, const std::string& altedShiftedKey)
{
	std::shared_ptr<ButtonComponent> button = std::make_shared<ButtonComponent>(mWindow, key, key, [this, key, shiftedKey, altedKey, altedShiftedKey]
	    {
		// OK validates the value, or inserts a newline in a multi-line field
		// when a modifier is active.
		if (key == _U("\uF058") || key.find("OK") != std::string::npos)
		{
			if (mMultiLine && (mShift || mAlt))
			{
				mText->startEditing();
				mText->textInput("\r\n");
				mText->stopEditing();
			}
			else
			{
				mOkCallback(mText->getValue());
				delete this;
			}
			return;
		}

		// DEL removes the last character.
		if (key == _U("\uF177") || key == "DEL")
		{
			mText->startEditing();
			mText->textInput("\b");
			mText->stopEditing();
			return;
		}

		// SPACE inserts a space even when the text field was not editing.
		if (key == _("SPACE") || key == " ")
		{
			mText->startEditing();
			mText->textInput(" ");
			mText->stopEditing();
			return;
		}

		// RESET clears the value and closes; CANCEL closes without saving.
		if (key == _("RESET"))
		{
			mOkCallback("");
			delete this;
			return;
		}

		if (key == _("CANCEL"))
		{
			delete this;
			return;
		}

		// AltGr variants may be empty: such a key does nothing.
		if (mAlt)
		{
			if (mShift && altedShiftedKey.empty())
				return;
			if (altedKey.empty())
				return;
		}

		mText->startEditing();

		// Pick the label matching the active modifiers.
		const char* text;
		if (mAlt && mShift)
			text = altedShiftedKey.c_str();
		else if (mAlt)
			text = altedKey.c_str();
		else if (mShift)
			text = shiftedKey.c_str();
		else
			text = key.c_str();

		mText->textInput(text);
		mText->stopEditing();

		if (Utils::String::isKorean(text) && mShift)
			shiftKeys(); }, false);

	// Keep all four labels so updateKeyboardButtons() can refresh the button
	// when Shift or AltGr changes.
	KeyboardButton kb(button, key, shiftedKey, altedKey, altedShiftedKey);
	keyboardButtons.push_back(kb);
	return button;
}
