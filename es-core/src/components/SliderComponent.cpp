#include "components/SliderComponent.h"

#include "resources/Font.h"
#include "LocaleES.h"
#include "Window.h"
#include "utils/HtmlColor.h"
#include "TextToSpeech.h"

#include <sstream>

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

int calculatePrecision(float step)
{
	std::string stepStr = std::to_string(step);   // Convert the float to string to inspect its representation
	size_t decimalPointPos = stepStr.find('.');   // Find the position of the decimal point

	if (decimalPointPos == std::string::npos)
	{
		// No decimal point found, return 0 (no decimals)
		return 0;
	}

	// Remove trailing zeros by trimming the string from the right
	stepStr.erase(stepStr.find_last_not_of('0') + 1, std::string::npos);

	// The number of decimal places is the number of characters after the decimal point
	return stepStr.length() - decimalPointPos - 1;
}

void SliderComponent::setAutoMode(bool isAuto)
{
	mIsAutoMode = isAuto;
	if (isAuto)
	{
		if (mValue < mMin)
			mValue = mMin - mSingleIncrement;   // Set to AUTO mode value
	}
	else
	{
		if (mValue == mMin - mSingleIncrement)
			mValue = mMin;   // Exit AUTO mode
	}
	onValueChanged();
}

void SliderComponent::setAuto(bool autoMode)
{
	if (autoMode)
	{
		// Set AUTO value to one step below the minimum
		mValue = mMin - mSingleIncrement;
	}
	else
	{
		// Ensure AUTO mode is properly exited
		if (mValue == (mMin - mSingleIncrement))
			mValue = mMin;
	}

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
			mMoveAccumulator -= MOVE_REPEAT_RATE;

			// Nothing is on the left of AUTO
			if (mIsAutoMode && getAuto() && mMoveRate < 0)
				continue;

			// Increment the value based on the move rate
			float newValue = mValue + mMoveRate;
			if (newValue < mMin)
				newValue = mMin;
			else if (newValue > mMax)
				newValue = mMax;

			setValue(newValue);
		}
	}

	GuiComponent::update(deltaTime);
}

void SliderComponent::setValue(float value)
{
	if (mValue == value)
		return;

	if (mIsAutoMode && value == (mMin - mSingleIncrement))
	{
		mValue = mMin - mSingleIncrement;   // AUTO
	}
	else
	{
		if (value < mMin)
			mValue = mMin;
		else if (value > mMax)
			mValue = mMax;
		else
			mValue = value;
	}

	onValueChanged();

	if (mValueChanged)
		mValueChanged(mValue);
}

float SliderComponent::getValue()
{
	return mValue;
}

void SliderComponent::sayValue()
{
	if (mIsAutoMode && getAuto())
	{
		TextToSpeech::getInstance()->say(_("AUTO"));
		return;
	}

	std::stringstream ss;
	ss << std::fixed;
	ss.precision(mSingleIncrement < 1 ? calculatePrecision(mSingleIncrement) : 0);
	ss << mValue << mSuffix;
	TextToSpeech::getInstance()->say(ss.str());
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
		std::stringstream ss;

		int precision = calculatePrecision(mSingleIncrement);

		if (mIsAutoMode && getAuto())
		{
			ss << "Auto";   // Display "AUTO"
		}
		else
		{
			ss << std::fixed;
			if (mSingleIncrement < 1)
			{
				ss.precision(precision);
			}
			else
			{
				ss.precision(0);
			}
			ss << mValue;
			ss << mSuffix;
		}

		const std::string val = ss.str();

		ss.str("");
		ss.clear();
		ss << std::fixed;
		if (mSingleIncrement < 1)
		{
			ss.precision(precision);
		}
		else
		{
			ss.precision(0);
		}
		ss << mMax;
		ss << mSuffix;
		const std::string max = ss.str();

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
		mKnob.setOpacity(getOpacity());
		mKnob.setPosition(((mValue - mMin) / (mMax - mMin)) * lineLength, mSize.y() / 2);
	}
}

std::vector<HelpPrompt> SliderComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt("left/right", _("CHANGE")));
	return prompts;
}
