#include "guis/GuiTextEditPopupKeyboard.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"

namespace
{
	std::string keyLabel(const EsTypingKey& key)
	{
		switch (key.kind)
		{
		case EsTypingKind::Reset:
			return _("RESET");
		case EsTypingKind::Cancel:
			return _("CANCEL");
		default:
			return Utils::RustText::text(key.label);
		}
	}

	std::string keyHelp(const EsTypingKey& key)
	{
		switch (key.kind)
		{
		case EsTypingKind::Shift:
			return _("SHIFTS FOR UPPER, LOWER, AND SPECIAL");
		case EsTypingKind::Alt:
			return _("ALT GR");
		default:
			return keyLabel(key);
		}
	}
}   // namespace

void GuiTextEditPopupKeyboard::buildKeyboard()
{
	const size_t count = es_typing_init(state(), Utils::RustText::view(EsLocale::language()), mMultiLine);
	mKeyboardGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(ES_TYPING_COLUMNS, ES_TYPING_ROWS));

	for (size_t i = 0; i < count; i++)
	{
		const EsTypingKey key = es_typing_key(state(), i);
		const auto& [column, row, columns, rows] = key.place;
		mKeys.push_back(makeButton(i, key));
		mKeyboardGrid->setEntry(mKeys.back(), Vector2i(column, row), true, true, Vector2i(columns, rows));
	}

	mGrid.setEntry(mKeyboardGrid, Vector2i(0, 2), true, true, Vector2i(2, 4));
}

std::shared_ptr<ButtonComponent> GuiTextEditPopupKeyboard::makeButton(size_t index, const EsTypingKey& key)
{
	const float padding = Renderer::getScreenWidth() * 0.0052083333f / 4.0f;

	auto button = std::make_shared<ButtonComponent>(mWindow, keyLabel(key), keyHelp(key), [this, index]
	    { pressKey(index); }, false);
	button->setPadding(Vector4f(padding, padding, padding, padding));
	button->setRenderNonFocusedBackground(false);
	return button;
}

// The key acts at once, like on a physical keyboard
void GuiTextEditPopupKeyboard::pressKey(size_t index)
{
	const EsTypingPressed pressed = es_typing_press(state(), index);

	switch (pressed.action)
	{
	case EsTypingAction::Accept:
		mOkCallback(mText->getValue());
		delete this;
		return;
	case EsTypingAction::Reset:
		mOkCallback("");
		delete this;
		return;
	case EsTypingAction::Cancel:
		delete this;
		return;
	case EsTypingAction::Write:
		mText->startEditing();
		mText->textInput(Utils::RustText::text(pressed.text).c_str());
		mText->stopEditing();
		break;
	case EsTypingAction::Nothing:
		break;
	}

	updateKeys();
}

void GuiTextEditPopupKeyboard::updateKeys()
{
	for (size_t i = 0; i < mKeys.size(); i++)
	{
		const auto& button = mKeys[i];
		const EsTypingKey key = es_typing_key(state(), i);

		if (key.kind == EsTypingKind::Shift || key.kind == EsTypingKind::Alt)
		{
			const bool isHeld = es_typing_is_held(state(), key.kind);
			button->setRenderNonFocusedBackground(isHeld);
			if (isHeld)
				button->setColorShift(0xFF0000FF);
			else
				button->removeColorShift();
			continue;
		}

		const std::string label = keyLabel(key);
		if (label == button->getText())
			continue;

		const auto size = button->getSize();
		button->setText(label, label, false);
		button->setSize(size);
	}
}

void GuiTextEditPopupKeyboard::shiftKeys()
{
	es_typing_shift(state());
	updateKeys();
}
