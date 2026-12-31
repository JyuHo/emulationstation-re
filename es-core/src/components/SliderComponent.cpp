#include "components/SliderComponent.h"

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

SliderComponent::SliderComponent(Window* window, float min, float max, float increment, const std::string& suffix, bool isAuto)
    : RustComponent(window), mSuffix(suffix)
{
	assert((min - max) != 0);

	const auto theme = ThemeData::getMenuTheme();
	std::string knob = Utils::FileSystem::getCanonicalPath(theme->Icons.knob);
	if (!ResourceManager::getInstance()->fileExists(knob))
		knob.clear();

	const EsSlider slider = { min, max, increment, (max + min) / 2, isAuto };
	es_slider_init(state(), TextureResource::all(), &slider, Utils::RustText::view(suffix), Utils::RustText::view(knob), theme->Text.color);

	setSize(es_slider_width(static_cast<float>(Renderer::getScreenWidth()), Renderer::isSmallScreen()), theme->Text.font->getLetterHeight());
}

void SliderComponent::setAuto(bool isAuto)
{
	es_slider_set_auto(state(), isAuto);
}

bool SliderComponent::getAuto() const
{
	return es_slider_is_auto(state());
}

void SliderComponent::setColor(unsigned int color)
{
	es_slider_set_color(state(), color);
}

void SliderComponent::update(int deltaTime)
{
	for (int elapsed = deltaTime; es_slider_elapse(state(), elapsed); elapsed = 0)
		onValueChanged();

	RustComponent::update(deltaTime);
}

void SliderComponent::setValue(float value)
{
	if (es_slider_set(state(), value))
		onValueChanged();
}

float SliderComponent::getValue()
{
	return es_slider_value(state());
}

void SliderComponent::onValueChanged()
{
	if (mValueChanged)
		mValueChanged(getValue());
}

void SliderComponent::sayValue() const
{
	std::string text;
	if (getAuto())
		text = _("AUTO");
	else
		es_slider_text(state(), &text, Utils::RustText::append);
	TextToSpeech::getInstance()->say(text);
}

void SliderComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	es_slider_fit(state(), Font::get(static_cast<int>(mSize.y()), FONT_PATH_LIGHT)->rust());
}

std::vector<HelpPrompt> SliderComponent::getHelpPrompts()
{
	return { HelpPrompt("left/right", _("CHANGE")) };
}
