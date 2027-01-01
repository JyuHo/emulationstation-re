#include "guis/GuiTextEditPopupKeyboard.h"
#include "LocaleES.h"
#include "es_rust_text_popup.h"
#include "renderers/Renderer.h"

namespace
{
	HelpPrompt helpPromptOf(EsTextPopupPrompt prompt)
	{
		switch (prompt)
		{
		case EsTextPopupPrompt::Back:
			return HelpPrompt(BUTTON_BACK, _("BACK"));
		case EsTextPopupPrompt::Reset:
			return HelpPrompt("x", _("RESET"));
		case EsTextPopupPrompt::Shift:
			return HelpPrompt("y", _("SHIFT"));
		case EsTextPopupPrompt::Ok:
			return HelpPrompt("start", _("OK"));
		case EsTextPopupPrompt::Space:
			return HelpPrompt("r", _("SPACE"));
		case EsTextPopupPrompt::Delete:
			return HelpPrompt("l", _("DELETE"));
		}
		return {};
	}

	void appendHelpPrompts(std::vector<HelpPrompt>& prompts, bool isKeyboard, bool hasOk)
	{
		es_text_popup_help_prompts(isKeyboard, hasOk, &prompts, [](void* out, EsTextPopupPrompt prompt)
		    { static_cast<std::vector<HelpPrompt>*>(out)->push_back(helpPromptOf(prompt)); });
	}

	void typeText(TextEditComponent* text, const char* typed)
	{
		const bool editing = text->isEditing();
		if (!editing)
			text->startEditing();

		text->textInput(typed);

		if (!editing)
			text->stopEditing();
	}
}   // namespace

void GuiTextEditPopupKeyboard::onSizeChanged()
{
	RustComponent::onSizeChanged();

	mBackground.fitTo(mSize, Vector3f::Zero(), Vector2f(-32, -32));

	const EsTextPopupOskLayout layout = es_text_popup_osk_layout(Renderer::getScreenWidth(), mSize.x(), mTitle->getFont()->getHeight(), mText->getSize().y());
	mText->setSize(layout.textWidth, mText->getSize().y());

	// update grid
	mGrid.setRowHeight(0, layout.titleRow);
	mGrid.setRowHeight(1, layout.textRow);
	mGrid.setRowHeight(2, mKeyboardGrid->getSize().y());
	mGrid.setSize(mSize);

	const EsTextPopupOskKeyboard keyboard = es_text_popup_osk_keyboard(Renderer::getScreenWidth(), mSize.x(), mKeyboardGrid->getSize().y(), mKeyboardGrid->getPosition().y());
	mKeyboardGrid->setSize(keyboard.width, keyboard.height);   // Small margin between buttons
	mKeyboardGrid->setPosition(keyboard.x, keyboard.y);
}

bool GuiTextEditPopupKeyboard::input(InputConfig* config, Input input)
{
	if (RustComponent::input(config, input))
		return true;

	const EsTextPopupAction action = es_text_popup_keyboard_input({
	    config->getDeviceId() == DEVICE_KEYBOARD,
	    input.id == SDLK_ESCAPE,
	    input.value,
	    config->isMappedTo("start", input),
	    config->isMappedTo(BUTTON_BACK, input),
	    config->isMappedTo("pageup", input),
	    config->isMappedTo("pagedown", input),
	    config->isMappedTo("y", input),
	    config->isMappedTo("x", input),
	    mOkCallback != nullptr,
	});

	if (action.accepts)
		mOkCallback(mText->getValue());

	if (action.deletes)
		typeText(mText.get(), "\b");

	if (action.spaces)
		typeText(mText.get(), " ");

	if (action.shifts)
		shiftKeys();

	if (action.resets)
		mOkCallback("");

	if (action.isUsed)
	{
		delete this;
		return true;
	}

	return false;
}

std::vector<HelpPrompt> GuiTextEditPopupKeyboard::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mGrid.getHelpPrompts();
	appendHelpPrompts(prompts, true, mOkCallback != nullptr);
	return prompts;
}
