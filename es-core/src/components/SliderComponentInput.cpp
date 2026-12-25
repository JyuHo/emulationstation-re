#include "components/SliderComponent.h"

#include "resources/Font.h"
#include "LocaleES.h"
#include "Window.h"
#include "utils/HtmlColor.h"

#define MOVE_REPEAT_DELAY 500
#define MOVE_REPEAT_RATE 40

bool SliderComponent::input(InputConfig* config, Input input)
{
	if (config->isMappedLike("left", input))
	{
		if (input.value)
		{
			if (mIsAutoMode && getAuto())
			{
				// If currently at AUTO, do nothing
				return input.value;
			}
			else if (mIsAutoMode && mValue <= mMin)
			{
				// If at or below the min, move to AUTO
				setValue(mMin - mSingleIncrement);
			}
			else
			{
				// Move left, decrease the value
				setValue(mValue - mSingleIncrement);
				mMoveRate = -mSingleIncrement;
				mMoveAccumulator = -MOVE_REPEAT_DELAY;
			}

			mMoveRate = -mSingleIncrement;
			mMoveAccumulator = -MOVE_REPEAT_DELAY;
			sayValue();
			return input.value;
		}
		else
		{
			mMoveRate = 0;
			mMoveAccumulator = -MOVE_REPEAT_DELAY;
			return input.value;
		}
	}
	if (config->isMappedLike("right", input))
	{
		if (input.value)
		{
			if (mIsAutoMode && getAuto())
			{
				// If at AUTO, move to min
				setValue(mMin);
			}
			else
			{
				// Move right, increase the value
				setValue(mValue + mSingleIncrement);
				mMoveRate = mSingleIncrement;
				mMoveAccumulator = -MOVE_REPEAT_DELAY;
			}

			mMoveRate = mSingleIncrement;
			mMoveAccumulator = -MOVE_REPEAT_DELAY;
			sayValue();
			return input.value;
		}
		else
		{
			mMoveRate = 0;
			mMoveAccumulator = -MOVE_REPEAT_DELAY;
			return input.value;
		}
	}

	return GuiComponent::input(config, input);
}

bool SliderComponent::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	auto ret = false;   // GuiComponent::hitTest(x, y, parentTransform, pResult);

	auto trans = getTransform() * parentTransform;

	mScreenX = trans.translation().x();

	if (mKnob.hitTest(x, y, trans, pResult))
	{
		if (pResult)
			pResult->push_back(this);

		mIsKnobHot = true;
	}

	return ret || mIsKnobHot;
}

bool SliderComponent::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button == 1)
	{
		if (pressed)
		{
			if (mIsKnobHot)
				mWindow->setMouseCapture(this);
		}
		else if (mWindow->hasMouseCapture(this))
			mWindow->releaseMouseCapture();

		return mWindow->hasMouseCapture(this);
	}

	return false;
}

void SliderComponent::onMouseMove(int x, int y)
{
	if (!mWindow->hasMouseCapture(this))
		return;

	float lineLength = mSize.x() - mKnob.getSize().x() - (mValueCache ? mValueCache->metrics.size.x() + 4 : 0);
	if (lineLength == 0)
		return;

	int pos = x - mScreenX;
	if (pos < 0)
		pos = 0;
	else if (pos >= lineLength)
		pos = lineLength;

	float value = (float)pos / lineLength;
	value = mMin + value * (mMax - mMin);

	// Special case for AUTO: If the position is at the extreme left, set to AUTO
	if (mIsAutoMode && pos == 0)
	{
		setValue(mMin - mSingleIncrement);   // Set to AUTO mode dynamically
	}
	else
	{
		setValue(value);
	}
}
