// The buttons and the mouse of a SliderComponent.
#include "components/SliderComponent.h"

#include "es_rust_controls.h"
#include "renderers/Renderer.h"
#include "InputConfig.h"
#include "Window.h"

bool SliderComponent::input(InputConfig* config, Input input)
{
	const bool isRight = config->isMappedLike("right", input);
	if (!isRight && !config->isMappedLike("left", input))
		return GuiComponent::input(config, input);

	es_slider_release(state());
	bool isChanged = false;
	if (input.value && es_slider_press(state(), isRight, &isChanged))
	{
		if (isChanged)
			onValueChanged();
		sayValue();
	}
	return input.value;
}

bool SliderComponent::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	Transform4x4f place = getTransform() * parentTransform;
	mScreenX = place.translation().x();

	float knob[4];
	mIsKnobHot = false;
	if (isVisible() && es_slider_knob(state(), knob))
	{
		place.translate(Vector3f(knob[0], knob[1], 0));
		mIsKnobHot = x != -1 && y != -1 && Renderer::getScreenRect(place, Vector2f(knob[2], knob[3]), true).contains(x, y);
	}

	if (mIsKnobHot && pResult != nullptr)
		pResult->push_back(this);
	return mIsKnobHot;
}

bool SliderComponent::onMouseClick(int button, bool pressed, int /*x*/, int /*y*/)
{
	if (button != 1)
		return false;

	if (!pressed && mWindow->hasMouseCapture(this))
		mWindow->releaseMouseCapture();
	else if (pressed && mIsKnobHot)
		mWindow->setMouseCapture(this);

	return mWindow->hasMouseCapture(this);
}

void SliderComponent::onMouseMove(int x, int /*y*/)
{
	if (mWindow->hasMouseCapture(this) && es_slider_drag(state(), x - mScreenX))
		onValueChanged();
}
