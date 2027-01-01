#include "guis/GuiTextEditPopupKeyboard.h"
#include "es_rust_text_popup.h"
#include "renderers/Renderer.h"

void GuiTextEditPopupKeyboard::finishLayout()
{
	const int32_t screen[2] = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	float size[2];
	mText->setSize(0, es_typing_size(state(), &screen, mText->getFont()->getHeight(), Renderer::ScreenSettings::fullScreenMenus(), &size));

	// The grid keeps the cursor inside the visible keys and lets the vertical
	// directions move between the text field and the keyboard.
	mGrid.setUnhandledInputCallback([this](InputConfig* config, Input input) -> bool
	    {
		const Vector2i cursor = mKeyboardGrid->getCursor();
		const EsTextPopupNavigation navigation = es_text_popup_navigate({
			config->isMappedLike("down", input),
			config->isMappedLike("up", input),
			config->isMappedLike("left", input),
			config->isMappedLike("right", input),
			mGrid.getSelectedComponent() == mKeyboardGrid,
			cursor.x(),
			cursor.y(),
			mKeyboardGrid->getGridSize().x(),
		});

		switch (navigation.target)
		{
		case EsTextPopupTarget::Text:
			mGrid.setCursorTo(mText);
			return true;
		case EsTextPopupTarget::Keyboard:
			mGrid.setCursorTo(mKeyboardGrid);
			return true;
		case EsTextPopupTarget::KeyboardCursor:
			mKeyboardGrid->setCursorTo(Vector2i(navigation.cursor[0], navigation.cursor[1]));
			return true;
		case EsTextPopupTarget::None:
		default:
			return false;
		} });

	setSize(size[0], size[1]);
	const float extent[2] = { mSize.x(), mSize.y() };
	const EsMenuScreen current = { Renderer::getScreenWidth(), Renderer::getScreenHeight() };
	const EsTextPopupFinish end = es_text_popup_finish(current, extent, mMultiLine);
	setPosition(end.position[0], end.position[1]);
	if (end.animates)
		animateTo(Vector2f(end.position[0], end.position[1]));
}
