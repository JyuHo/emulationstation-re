#include "components/TextEditComponent.h"
#include "renderers/Renderer.h"

#include "resources/Font.h"
#include "utils/RustText.h"
#include "LocaleES.h"
#include "Window.h"

#define TEXT_PADDING_VERT 2

TextEditComponent::TextEditComponent(Window* window)
    : RustComponent(window),
      mBox(window, ":/textinput_ninepatch.png"),
      mFont(Font::get(FONT_SIZE_MEDIUM, FONT_PATH_LIGHT))
{
	es_field_init(state(), mFont->getHeight(), ThemeData::getMenuTheme()->Text.color);

	mBox.setImagePath(ThemeData::getMenuTheme()->Icons.textinput_ninepatch);

	addChild(&mBox);

	onFocusLost();

	setSize(4096, mFont->getHeight() + TEXT_PADDING_VERT);
}

void TextEditComponent::onFocusGained()
{
	es_field_focus(state(), true);
	mBox.setImagePath(ThemeData::getMenuTheme()->Icons.textinput_ninepatch_active);

	mWindow->postToUiThread([this]()
	    { startEditing(); });
}

void TextEditComponent::onFocusLost()
{
	es_field_focus(state(), false);
	mBox.setImagePath(ThemeData::getMenuTheme()->Icons.textinput_ninepatch);

	mWindow->postToUiThread([this]()
	    { stopEditing(); });
}

void TextEditComponent::onSizeChanged()
{
	RustComponent::onSizeChanged();
	mBox.fitTo(mSize, Vector3f::Zero(), Vector2f(-34, -32 - TEXT_PADDING_VERT));
	onTextChanged();   // wrap point probably changed
}

void TextEditComponent::setValue(const std::string& val)
{
	es_field_set_text(state(), Utils::RustText::view(val));
	onTextChanged();
}

std::string TextEditComponent::getValue() const
{
	return Utils::RustText::text(es_field_text(state()).text);
}

void TextEditComponent::update(int deltaTime)
{
	if (es_field_is_waiting(state()) && !hasAnyKeyPressed())
	{
		SDL_StartTextInput(Renderer::getSDLWindow());
		es_field_edit(state(), true, false);
	}

	RustComponent::update(deltaTime);

	while (es_field_repeat(state()))
		placeCursor(true);
}

void TextEditComponent::setCursor(size_t pos)
{
	es_field_set_cursor(state(), pos);
	placeCursor(true);
}

void TextEditComponent::onTextChanged()
{
	const float wrap = es_field_wrap(state());
	const std::string text = wrap != 0 ? mFont->wrapText(getValue(), wrap) : getValue();
	mTextCache = std::unique_ptr<TextCache>(mFont->buildTextCache(text, 0, 0, (ThemeData::getMenuTheme()->Text.color & 0xFFFFFF00) | getOpacity()));
	placeCursor(false);
}

void TextEditComponent::placeCursor(bool isFollowed)
{
	const float wrap = es_field_wrap(state());
	const std::string text = getValue();
	const size_t cursor = es_field_text(state()).cursor;

	float place[2] = {};
	if (wrap != 0)
	{
		const Vector2f offset = mFont->getWrappedTextCursorOffset(text, wrap, cursor);
		place[0] = offset.x();
		place[1] = offset.y();
	}
	else
		place[0] = mFont->sizeText(text.substr(0, cursor)).x();
	es_field_set_place(state(), &place, isFollowed);
}

std::vector<HelpPrompt> TextEditComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;

	if (isEditing())
		prompts.push_back(HelpPrompt("up/down/left/right", _("MOVE CURSOR")));
	else
		prompts.push_back(HelpPrompt(BUTTON_OK, _("EDIT")));

	return prompts;
}
