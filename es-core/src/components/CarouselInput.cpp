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

int CarouselComponent::moveCursorFast(bool forward)
{
	return es_carousel_ten_further(mCursor, forward, mEntries.size());
}

bool CarouselComponent::input(InputConfig* config, Input input)
{
	if (input.value != 0)
	{
		switch (getType())
		{
		case CarouselType::VERTICAL:
		case CarouselType::VERTICAL_WHEEL:
			if (config->isMappedLike("up", input) || config->isMappedLike("l2", input))
			{
				listInput(-1);
				return true;
			}
			if (config->isMappedLike("down", input) || config->isMappedLike("r2", input))
			{
				listInput(1);
				return true;
			}
			if (config->isMappedTo("pagedown", input))
			{
				int cursor = moveCursorFast(true);
				listInput(cursor - mCursor);
				return true;
			}
			if (config->isMappedTo("pageup", input))
			{
				int cursor = moveCursorFast(false);
				listInput(cursor - mCursor);
				return true;
			}

			break;
		case CarouselType::HORIZONTAL:
		case CarouselType::HORIZONTAL_WHEEL:
		default:
			if (config->isMappedLike("left", input) || config->isMappedLike("l2", input))
			{
				listInput(-1);
				return true;
			}
			if (config->isMappedLike("right", input) || config->isMappedLike("r2", input))
			{
				listInput(1);
				return true;
			}
			if (config->isMappedTo("pagedown", input))
			{
				int cursor = moveCursorFast(true);
				listInput(cursor - mCursor);
				return true;
			}
			if (config->isMappedTo("pageup", input))
			{
				int cursor = moveCursorFast(false);
				listInput(cursor - mCursor);
				return true;
			}

			break;
		}
	}
	else
	{
		if (config->isMappedLike("left", input) ||
		    config->isMappedLike("right", input) ||
		    config->isMappedLike("up", input) ||
		    config->isMappedLike("down", input) ||
		    config->isMappedLike("pagedown", input) ||
		    config->isMappedLike("pageup", input) ||
		    config->isMappedLike("l2", input) ||
		    config->isMappedLike("r2", input))
			listInput(0);
	}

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
