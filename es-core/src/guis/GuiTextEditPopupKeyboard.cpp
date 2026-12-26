#include "guis/GuiTextEditPopupKeyboard.h"

GuiTextEditPopupKeyboard::GuiTextEditPopupKeyboard(Window* window, const std::string& title, const std::string& initValue,
    const std::function<void(const std::string&)>& okCallback, bool multiLine, const std::string& acceptBtnText)
    : RustComponent(window), mBackground(window, ":/frame.png"), mGrid(window, Vector2i(1, 6)), mMultiLine(multiLine)
{
	setTag("popup");

	mOkCallback = okCallback;

	// The popup is built in three steps so the theme setup, the keyboard grid
	// and the final sizing stay independent from each other.
	setupLayout(title, initValue);
	buildKeyboard();
	finishLayout();
}
