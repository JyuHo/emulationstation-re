#include "components/SliderComponent.h"
#include "es_rust.h"

#include "resources/Font.h"
#include "LocaleES.h"
#include "Window.h"
#include "utils/HtmlColor.h"
#include "utils/RustText.h"
#include "TextToSpeech.h"

#define MOVE_REPEAT_DELAY 500
#define MOVE_REPEAT_RATE 40

SliderComponent::SliderComponent(Window* window, float min, float max, float increment, const std::string& suffix, bool isAuto)
    : GuiComponent(window),
      mMin(min),
      mMax(max),
      mValue(isAuto ? min - increment : (max + min) / 2),
      mSingleIncrement(increment),
      mMoveRate(0),
      mMoveAccumulator(0),
      mKnob(window),
      mSuffix(suffix),
      mIsAutoMode(isAuto)
{
	assert((min - max) != 0);

	auto menuTheme = ThemeData::getMenuTheme();
	mColor = menuTheme->Text.color;

	mScreenX = -1;
	mIsKnobHot = false;

	// some sane default value
	mValue = (max + min) / 2;

	mKnob.setOrigin(0.5f, 0.5f);
	mKnob.setImage(ThemeData::getMenuTheme()->Icons.knob);
	mKnob.setColorShift(mColor);

	if (Renderer::isSmallScreen())
		setSize(Renderer::getScreenWidth() * 0.25f, menuTheme->Text.font->getLetterHeight());
	else
		setSize(Renderer::getScreenWidth() * 0.15f, menuTheme->Text.font->getLetterHeight());
}

EsSlider SliderComponent::getSlider() const
{
	return { mMin, mMax, mSingleIncrement, mValue, mIsAutoMode };
}

void SliderComponent::setAuto(bool autoMode)
{
	// AUTO is one step below the minimum
	if (autoMode)
		mValue = mMin - mSingleIncrement;
	else if (getAuto())
		mValue = mMin;

	onValueChanged();
}

bool SliderComponent::getAuto() const
{
	return mValue == (mMin - mSingleIncrement);
}

void SliderComponent::onOpacityChanged()
{
	mKnob.setOpacity(getOpacity());

	if (mValueCache)
		mValueCache->setColor(getCurColor());
}

unsigned int SliderComponent::getCurColor() const
{
	return Utils::HtmlColor::applyColorOpacity(mColor, getOpacity());
}

void SliderComponent::setColor(unsigned int color)
{
	mColor = color;
	mKnob.setColorShift(mColor);
	onValueChanged();
}

void SliderComponent::update(int deltaTime)
{
	if (mMoveRate != 0)
	{
		mMoveAccumulator += deltaTime;
		while (mMoveAccumulator >= MOVE_REPEAT_RATE)
		{
			const EsSlider slider = getSlider();
			setValue(es_slider_moved(&slider, mMoveRate > 0, true));

			mMoveAccumulator -= MOVE_REPEAT_RATE;
		}
	}

	GuiComponent::update(deltaTime);
}

void SliderComponent::setValue(float value)
{
	EsSlider slider = getSlider();
	if (!es_slider_set(&slider, value))
		return;

	mValue = slider.value;
	onValueChanged();

	if (mValueChanged)
		mValueChanged(mValue);
}

float SliderComponent::getValue()
{
	return mValue;
}

std::string SliderComponent::getText(float value) const
{
	const EsSlider slider = getSlider();
	std::string text;
	es_slider_text(&slider, value, Utils::RustText::view(mSuffix), &text, Utils::RustText::append);
	return text;
}

void SliderComponent::sayValue()
{
	if (mIsAutoMode && getAuto())
	{
		TextToSpeech::getInstance()->say(_("AUTO"));
		return;
	}

	TextToSpeech::getInstance()->say(getText(mValue));
}

void SliderComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	mFont = Font::get((int)(mSize.y()), FONT_PATH_LIGHT);
	onValueChanged();
}

void SliderComponent::onValueChanged()
{
	if (mFont)
	{
		const std::string val = mIsAutoMode && getAuto() ? "Auto" : getText(mValue);
		const std::string max = getText(mMax);

		Vector2f textSize = mFont->sizeText(max);
		mValueCache = std::shared_ptr<TextCache>(mFont->buildTextCache(val, mSize.x() - textSize.x(), (mSize.y() - textSize.y()) / 2, getCurColor()));
		mValueCache->metrics.size[0] = textSize.x();   // fudge the width
	}

	mKnob.setResize(0, mSize.y() * 0.7f);
	float lineLength = mSize.x() - mKnob.getSize().x() - (mValueCache ? mValueCache->metrics.size.x() + 4 : 0);

	if (mIsAutoMode && getAuto())
	{
		mKnob.setOpacity(0.0f);
		mKnob.setPosition(-mKnob.getSize().x(), mSize.y() / 2);
	}
	else
	{
		const EsSlider slider = getSlider();
		mKnob.setOpacity(getOpacity());
		mKnob.setPosition(es_slider_place(&slider, lineLength), mSize.y() / 2);
	}
}

std::vector<HelpPrompt> SliderComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt("left/right", _("CHANGE")));
	return prompts;
}
