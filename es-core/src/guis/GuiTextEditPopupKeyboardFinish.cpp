#include "guis/GuiTextEditPopupKeyboard.h"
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
		if (config->isMappedLike("down", input))
		{
			mGrid.setCursorTo(mText);
			return true;
		}

		if (config->isMappedLike("up", input))
		{
			mGrid.setCursorTo(mKeyboardGrid);
			return true;
		}

		if (mGrid.getSelectedComponent() != mKeyboardGrid)
			return false;

		if (config->isMappedLike("left", input))
		{
			Vector2i curCursor = mKeyboardGrid->getCursor();
			mKeyboardGrid->setCursorTo(Vector2i(mKeyboardGrid->getGridSize().x() - 1, curCursor.y()));
			return true;
		}

		if (config->isMappedLike("right", input))
		{
			Vector2i curCursor = mKeyboardGrid->getCursor();
			mKeyboardGrid->setCursorTo(Vector2i(0, curCursor.y()));
			return true;
		}

		return false; });

	setSize(size[0], size[1]);
	const Vector2f place((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2);
	setPosition(place.x(), place.y());
	if (!mMultiLine)
		animateTo(place);
}
