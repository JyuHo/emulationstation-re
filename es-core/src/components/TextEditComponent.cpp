#include "components/TextEditComponent.h"
#include "renderers/Renderer.h"

#include "resources/Font.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "Window.h"

#define TEXT_PADDING_HORIZ 10
#define TEXT_PADDING_VERT 2

#define CURSOR_REPEAT_START_DELAY 500
#define CURSOR_REPEAT_SPEED 28   // lower is faster

#define BLINKTIME 1000

TextEditComponent::TextEditComponent(Window* window)
    : GuiComponent(window),
      mFocused(false), mEditing(false),
      mCursor(0), mCursorRepeatDir(0), mScrollOffset(0.0f, 0.0f), mBox(window, ":/textinput_ninepatch.png"),
      mFont(Font::get(FONT_SIZE_MEDIUM, FONT_PATH_LIGHT))
{
	mBlinkTime = 0;
	mDeferTextInputStart = false;

	auto theme = ThemeData::getMenuTheme();
	mBox.setImagePath(ThemeData::getMenuTheme()->Icons.textinput_ninepatch);

	addChild(&mBox);

	onFocusLost();

	setSize(4096, mFont->getHeight() + TEXT_PADDING_VERT);
}

void TextEditComponent::onFocusGained()
{
	mFocused = true;
	mBox.setImagePath(ThemeData::getMenuTheme()->Icons.textinput_ninepatch_active);

	mWindow->postToUiThread([this]()
	    { startEditing(); });
}

void TextEditComponent::onFocusLost()
{
	mFocused = false;
	mBox.setImagePath(ThemeData::getMenuTheme()->Icons.textinput_ninepatch);

	mWindow->postToUiThread([this]()
	    { stopEditing(); });
}

void TextEditComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	mBox.fitTo(mSize, Vector3f::Zero(), Vector2f(-34, -32 - TEXT_PADDING_VERT));
	onTextChanged();   // wrap point probably changed
}

void TextEditComponent::setValue(const std::string& val)
{
	mText = val;
	onTextChanged();
}

std::string TextEditComponent::getValue() const
{
	return mText;
}

void TextEditComponent::update(int deltaTime)
{
	if (mEditing && mDeferTextInputStart)
	{
		if (!hasAnyKeyPressed())
		{
			SDL_StartTextInput(Renderer::getSDLWindow());
			mDeferTextInputStart = false;
		}
	}

	mBlinkTime += deltaTime;
	if (mBlinkTime >= BLINKTIME)
		mBlinkTime = 0;

	updateCursorRepeat(deltaTime);
	GuiComponent::update(deltaTime);
}

void TextEditComponent::updateCursorRepeat(int deltaTime)
{
	if (mCursorRepeatDir == 0)
		return;

	mCursorRepeatTimer += deltaTime;
	while (mCursorRepeatTimer >= CURSOR_REPEAT_SPEED)
	{
		moveCursor(mCursorRepeatDir);
		mCursorRepeatTimer -= CURSOR_REPEAT_SPEED;
	}
}

void TextEditComponent::moveCursor(int amt)
{
	mCursor = (unsigned int)Utils::String::moveCursor(mText, mCursor, amt);
	onCursorChanged();
}

void TextEditComponent::setCursor(size_t pos)
{
	if (pos == std::string::npos)
		mCursor = (unsigned int)mText.length();
	else
		mCursor = (int)pos;

	moveCursor(0);
}

void TextEditComponent::onTextChanged()
{
	std::string wrappedText = (isMultiline() ? mFont->wrapText(mText, getTextAreaSize().x()) : mText);
	mTextCache = std::unique_ptr<TextCache>(mFont->buildTextCache(wrappedText, 0, 0, (ThemeData::getMenuTheme()->Text.color & 0xFFFFFF00) | getOpacity()));

	if (mCursor > mText.length())
		mCursor = (unsigned int)mText.length();
}

void TextEditComponent::onCursorChanged()
{
	if (isMultiline())
	{
		Vector2f textSize = mFont->getWrappedTextCursorOffset(mText, getTextAreaSize().x(), mCursor);

		if (mScrollOffset.y() + getTextAreaSize().y() < textSize.y() + mFont->getHeight())   // need to scroll down?
		{
			mScrollOffset[1] = textSize.y() - getTextAreaSize().y() + mFont->getHeight();
		}
		else if (mScrollOffset.y() > textSize.y())   // need to scroll up?
		{
			mScrollOffset[1] = textSize.y();
		}
	}
	else
	{
		Vector2f cursorPos = mFont->sizeText(mText.substr(0, mCursor));

		if (mScrollOffset.x() + getTextAreaSize().x() < cursorPos.x())
		{
			mScrollOffset[0] = cursorPos.x() - getTextAreaSize().x();
		}
		else if (mScrollOffset.x() > cursorPos.x())
		{
			mScrollOffset[0] = cursorPos.x();
		}
	}
}

std::vector<HelpPrompt> TextEditComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;

	if (mEditing)
		prompts.push_back(HelpPrompt("up/down/left/right", _("MOVE CURSOR")));
	else
		prompts.push_back(HelpPrompt(BUTTON_OK, _("EDIT")));

	return prompts;
}
