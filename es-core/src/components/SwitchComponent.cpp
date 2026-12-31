#include "components/SwitchComponent.h"

#include "es_rust_controls.h"
#include "es_rust_core_components_b.h"
#include "resources/Font.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "InputConfig.h"
#include "LocaleES.h"
#include "TextToSpeech.h"
#include "ThemeData.h"

SwitchComponent::SwitchComponent(Window* window, bool state, bool hasAuto, bool autoState)
    : RustComponent(window)
{
	const auto theme = ThemeData::getMenuTheme();
	const auto picture = [](const std::string& path)
	{
		const std::string file = Utils::FileSystem::getCanonicalPath(path);
		return ResourceManager::getInstance()->fileExists(file) ? file : "";
	};
	const std::string on = picture(theme->Icons.on);
	const std::string off = picture(theme->Icons.off);
	const std::string automatic = picture(theme->Icons.onoffauto);

	const auto font = theme->Text.font;
	const float height = font != nullptr ? font->getHeight(1.1f) : Font::get(FONT_SIZE_MEDIUM)->getLetterHeight();
	const EsSwitchLook look = { Utils::RustText::view(on), Utils::RustText::view(off), Utils::RustText::view(automatic), theme->Text.color, height, EsLocale::isRTL() };
	es_switch_init(this->state(), TextureResource::all(), &look, { state, hasAuto, autoState });
	Vector2f size;   // not in the state, that Rust changes meanwhile
	es_switch_size(this->state(), &size.x());
	mSize = size;
}

void SwitchComponent::setColor(unsigned int color)
{
	es_switch_set_color(state(), color);
}

void SwitchComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	es_switch_fit(state());
}

bool SwitchComponent::input(InputConfig* config, Input input)
{
	if (!input.value)
		return false;

	EsPress press;
	if (config->isMappedTo(BUTTON_OK, input))
		press = ES_PRESS_OK;
	else if (config->isMappedLike("left", input))
		press = ES_PRESS_LEFT;
	else if (config->isMappedLike("right", input))
		press = ES_PRESS_RIGHT;
	else
		return false;

	if (!es_switch_press(state(), press))
		return false;

	onStateChanged();
	sayState();
	return true;
}

bool SwitchComponent::getState() const
{
	return es_switch_get(state()).isOn;
}

void SwitchComponent::setState(bool isOn)
{
	es_switch_start(state(), isOn);
	onStateChanged();
}

std::string SwitchComponent::getValue() const
{
	const EsSwitch now = es_switch_get(state());
	const uint8_t value = es_switch_text_value(now.isOn, now.hasAuto, now.isAuto);
	if (value == 2)
		return "auto";
	return value == 1 ? "true" : "false";
}

void SwitchComponent::setValue(const std::string& value)
{
	EsSwitch now = es_switch_get(state());
	const EsSwitchSetValue parsed = es_switch_set_value(now.hasAuto, Utils::RustText::view(value));
	now.isAuto = parsed.isAuto;
	if (parsed.updateOn)
		now.isOn = parsed.isOn;
	es_switch_set(state(), now);
	onStateChanged();
}

bool SwitchComponent::hasAuto() const
{
	return es_switch_get(state()).hasAuto;
}

void SwitchComponent::setHasAuto(bool hasAuto)
{
	EsSwitch now = es_switch_get(state());
	now.hasAuto = hasAuto;
	es_switch_set(state(), now);
}

bool SwitchComponent::getAutoState() const
{
	return es_switch_get(state()).isAuto;
}

void SwitchComponent::setAutoState(bool isAuto)
{
	EsSwitch now = es_switch_get(state());
	now.isAuto = isAuto;
	es_switch_set(state(), now);
}

void SwitchComponent::sayState() const
{
	const EsSwitch now = es_switch_get(state());
	const uint8_t choice = es_switch_say_choice(now.isOn, now.hasAuto, now.isAuto);
	TextToSpeech::getInstance()->say(choice == 0 ? _("AUTO") : (choice == 1 ? _("ENABLED") : _("DISABLED")));
}

void SwitchComponent::onStateChanged() const
{
	if (mOnChangedCallback != nullptr)
		mOnChangedCallback();
}

std::vector<HelpPrompt> SwitchComponent::getHelpPrompts()
{
	return { HelpPrompt(BUTTON_OK, _("CHANGE")) };
}

bool SwitchComponent::changed() const
{
	return es_switch_is_changed(state());
}
