#include "guis/GuiTextEditPopupKeyboard.h"
#include "renderers/Renderer.h"

#define OSK_WIDTH (Renderer::ScreenSettings::fullScreenMenus() ? Renderer::getScreenWidth() : Renderer::getScreenWidth() * 0.78f)
#define OSK_HEIGHT (Renderer::ScreenSettings::fullScreenMenus() ? Renderer::getScreenHeight() : Renderer::getScreenHeight() * 0.60f)

void GuiTextEditPopupKeyboard::finishLayout()
{
	// Determine size from text size
	float textHeight = mText->getFont()->getHeight();
	if (mMultiLine)
		textHeight *= 4;

	mText->setSize(0, textHeight);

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

	// If multiline, set all dimensions back to default, else draw size for keyboard.
	if (mMultiLine)
	{
		if (Renderer::ScreenSettings::fullScreenMenus())
			setSize(OSK_WIDTH, Renderer::getScreenHeight());
		else
			setSize(OSK_WIDTH, OSK_HEIGHT - mText->getFont()->getHeight() + textHeight);

		setPosition((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2);
	}
	else
	{
		setSize(OSK_WIDTH, OSK_HEIGHT);
		setPosition((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2);
		animateTo(Vector2f((Renderer::getScreenWidth() - mSize.x()) / 2, (Renderer::getScreenHeight() - mSize.y()) / 2));
	}
}
