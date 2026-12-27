#include "components/SliderComponent.h"
#include "es_rust.h"

#include "resources/Font.h"
#include "LocaleES.h"
#include "Window.h"
#include "utils/HtmlColor.h"

#define MOVE_REPEAT_DELAY 500
#define MOVE_REPEAT_RATE 40

bool SliderComponent::input(InputConfig* config, Input input)
{
	const bool isRight = config->isMappedLike("right", input);
	if (isRight || config->isMappedLike("left", input))
	{
		mMoveRate = 0;
		mMoveAccumulator = -MOVE_REPEAT_DELAY;

		// Nothing is on the left of AUTO
		if (input.value && (isRight || !mIsAutoMode || !getAuto()))
		{
			const EsSlider slider = getSlider();
			setValue(es_slider_moved(&slider, isRight, false));
			mMoveRate = isRight ? mSingleIncrement : -mSingleIncrement;
			sayValue();
		}

		return input.value;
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

	const EsSlider slider = getSlider();
	setValue(es_slider_at(&slider, x - mScreenX, lineLength));
}
