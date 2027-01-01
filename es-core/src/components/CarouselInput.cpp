#include "CarouselComponent.h"
#include "Settings.h"
#include "Log.h"
#include "animations/LambdaAnimation.h"
#include "Sound.h"
#include "LocaleES.h"
#include "InputManager.h"
#include "Window.h"
#include "Log.h"
#include "BindingManager.h"
#include "es_rust_carousel_component.h"

int CarouselComponent::moveCursorFast(bool forward)
{
	return es_carousel_ten_further(mCursor, forward, mEntries.size());
}

bool CarouselComponent::input(InputConfig* config, Input input)
{
	EsCarouselComponentInputKeys keys = {};
	keys.up = config->isMappedLike("up", input);
	keys.down = config->isMappedLike("down", input);
	keys.left = config->isMappedLike("left", input);
	keys.right = config->isMappedLike("right", input);
	keys.l2 = config->isMappedLike("l2", input);
	keys.r2 = config->isMappedLike("r2", input);
	keys.pageUp = config->isMappedLike("pageup", input);
	keys.pageDown = config->isMappedLike("pagedown", input);
	if (input.value != 0)
	{
		keys.pageUpTo = config->isMappedTo("pageup", input);
		keys.pageDownTo = config->isMappedTo("pagedown", input);
	}

	const EsCarouselComponentInput action = es_carousel_component_input(mOptions->kind, input.value != 0, &keys);
	if (action == EsCarouselComponentInput::Previous)
	{
		listInput(-1);
		return true;
	}
	if (action == EsCarouselComponentInput::Next)
	{
		listInput(1);
		return true;
	}
	if (action == EsCarouselComponentInput::PreviousPage || action == EsCarouselComponentInput::NextPage)
	{
		const int cursor = moveCursorFast(action == EsCarouselComponentInput::NextPage);
		listInput(cursor - mCursor);
		return true;
	}
	if (action == EsCarouselComponentInput::Stop)
		listInput(0);

	return GuiComponent::input(config, input);
}

std::vector<HelpPrompt> CarouselComponent::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;

	if (isVertical())
		prompts.push_back(HelpPrompt("up/down", _("CHOOSE")));
	else
		prompts.push_back(HelpPrompt("left/right", _("CHOOSE")));

	return prompts;
}

bool CarouselComponent::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button != 1)
		return false;

	updateItems();
	if (pressed)
	{
		es_carousel_press(state(), x, y);
		mWindow->setMouseCapture(this);
	}
	else if (mWindow->hasMouseCapture(this))
	{
		mWindow->releaseMouseCapture();

		if (es_carousel_is_away(state()))
		{
			mLastCursor = -1;
			mLastCursorState = CursorState::CURSOR_STOPPED;
			onCursorChanged(CursorState::CURSOR_STOPPED);
		}

		updateItems();
		if (es_carousel_release(state()))
			InputManager::getInstance()->sendMouseClick(mWindow, 1);
	}

	return true;
}

void CarouselComponent::onMouseMove(int x, int y)
{
	if (!mWindow->hasMouseCapture(this))
		return;

	updateItems();
	const int item = es_carousel_drag(state(), x, y);
	if (item < 0)
		return;

	// the logos stay where the mouse has put them
	const float camera = es_carousel_camera(state());

	if (mLastCursor == item)
		mLastCursor = -1;

	mCursor = item;

	onCursorChanged(CursorState::CURSOR_STOPPED);
	stopAllAnimations();

	mCursor = item;
	es_carousel_set_camera(state(), camera);
}

bool CarouselComponent::onMouseWheel(int delta)
{
	listInput(-delta);
	mScroll.velocity = 0;
	return true;
}
