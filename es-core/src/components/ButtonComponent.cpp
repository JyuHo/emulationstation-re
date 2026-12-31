#include "components/ButtonComponent.h"

#include "es_rust_controls.h"
#include "es_rust_core_components_b.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "InputConfig.h"
#include "TextToSpeech.h"
#include "ThemeData.h"
#include "Window.h"

ButtonComponent::ButtonComponent(Window* window, const std::string& text, const std::string& helpText, const std::function<void()>& func, bool upperCase)
    : RustComponent(window), mPressedFunc(func)
{
	const auto theme = ThemeData::getMenuTheme();
	const std::string path = Utils::FileSystem::getCanonicalPath(theme->Button.path);
	const std::string filledPath = Utils::FileSystem::getCanonicalPath(theme->Button.filledPath);
	const EsButtonLook look = {
		Utils::RustText::view(path),
		Utils::RustText::view(filledPath),
		{ theme->Button.cornerSize.x(), theme->Button.cornerSize.y() },
		{ theme->Text.color, theme->Text.selectedColor },
		{ theme->Text.color, theme->Text.selectorColor },
	};
	es_button_init(state(), TextureResource::all(), &look, theme->Text.font->rust(), mPressedFunc != nullptr);
	setText(text, helpText, upperCase);
}

void ButtonComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	es_button_fit(state());
}

void ButtonComponent::onPaddingChanged()
{
	onSizeChanged();
}

void ButtonComponent::press() const
{
	if (es_button_press_allowed(mEnabled, mPressedFunc != nullptr))
		mPressedFunc();
}

bool ButtonComponent::input(InputConfig* config, Input input)
{
	if (!config->isMappedTo(BUTTON_OK, input) || input.value == 0)
		return GuiComponent::input(config, input);

	press();
	return true;
}

void ButtonComponent::setText(const std::string& text, const std::string& helpText, bool upperCase)
{
	mText = upperCase ? Utils::String::toUpper(text) : text;
	mHelpText = helpText;

	Vector2f size;
	es_button_set_text(state(), Utils::RustText::view(mText), &size.x());
	setSize(size);
	updateHelpPrompts();
}

void ButtonComponent::onFocusGained()
{
	if (mFocused)
		return;

	mFocused = true;
	es_button_select(state(), true);
	TextToSpeech::getInstance()->say(mText, true);
}

void ButtonComponent::onFocusLost()
{
	if (!mFocused)
		return;

	mFocused = false;
	es_button_select(state(), false);
}

void ButtonComponent::setEnabled(bool isEnabled)
{
	mEnabled = isEnabled;
	es_button_set_usable(state(), es_button_press_allowed(mEnabled, mPressedFunc != nullptr));
}

void ButtonComponent::setColorShift(unsigned int color)
{
	const uint32_t own = color;
	es_button_set_color(state(), &own);
}

void ButtonComponent::removeColorShift()
{
	es_button_set_color(state(), nullptr);
}

void ButtonComponent::setRenderNonFocusedBackground(bool hasFrame)
{
	es_button_set_frame(state(), hasFrame);
}

std::vector<HelpPrompt> ButtonComponent::getHelpPrompts()
{
	return { HelpPrompt(BUTTON_OK, mHelpText.empty() ? mText : mHelpText) };
}

void ButtonComponent::setMousePressed(bool isPressed)
{
	mMousePressed = isPressed;
	es_button_set_pressed(state(), isPressed);
}

bool ButtonComponent::onMouseClick(int button, bool pressed, int /*x*/, int /*y*/)
{
	if (button != 1)
		return false;

	if (pressed)
	{
		setMousePressed(true);
		mWindow->setMouseCapture(this);
	}
	else if (mMousePressed)
	{
		mWindow->releaseMouseCapture();
		setMousePressed(false);
		if (mIsMouseOver)
			press();   // it can delete this component
	}
	return true;
}
