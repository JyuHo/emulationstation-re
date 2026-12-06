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

// buffer values for scrolling velocity (left, stopped, right)
const int logoBuffersLeft[] = { -5, -2, -1 };
const int logoBuffersRight[] = { 1, 2, 5 };

int CarouselComponent::moveCursorFast(bool forward)
{
	int value = mCursor;
	int count = forward ? 10 : -10;
	int sz = mEntries.size();

	if (count >= sz)
		return value;

	value += count;
	if (value < 0)
		value += sz;
	if (value >= sz)
		value -= sz;

	return value;
}

bool CarouselComponent::input(InputConfig* config, Input input)
{
	if (input.value != 0)
	{
		switch (mType)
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

	if (mType == CarouselType::VERTICAL || mType == CarouselType::VERTICAL_WHEEL)
		prompts.push_back(HelpPrompt("up/down", _("CHOOSE")));
	else
		prompts.push_back(HelpPrompt("left/right", _("CHOOSE")));

	return prompts;
}

bool CarouselComponent::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button != 1)
		return false;

	if (pressed)
	{
		mPressedPoint = Vector2i(x, y);
		mPressedCursor = mCursor;
		mWindow->setMouseCapture(this);
	}
	else if (mWindow->hasMouseCapture(this))
	{
		mWindow->releaseMouseCapture();

		mPressedPoint = Vector2i(-1, -1);

		if (mCamOffset != mCursor)
		{
			mLastCursor = -1;
			mLastCursorState = CursorState::CURSOR_STOPPED;
			onCursorChanged(CursorState::CURSOR_STOPPED);
		}

		if (mPressedCursor == mCursor)
			InputManager::getInstance()->sendMouseClick(mWindow, 1);
	}

	return true;
}

#define CAROUSEL_MOUSE_SPEED 100.0f

void CarouselComponent::onMouseMove(int x, int y)
{
	if (mPressedPoint.x() != -1 && mPressedPoint.y() != -1 && mWindow->hasMouseCapture(this))
	{
		mPressedCursor = -1;

		if (isHorizontalCarousel())
		{
			float speed = CAROUSEL_MOUSE_SPEED;
			if (mMaxLogoCount > 1)
				speed = mSize.x() / mMaxLogoCount;

			if (mType == CarouselType::HORIZONTAL_WHEEL)
				speed *= 2;

			mCamOffset += (mPressedPoint.x() - x) / speed;
		}
		else
		{
			float speed = CAROUSEL_MOUSE_SPEED;
			if (mMaxLogoCount > 1)
				speed = mSize.y() / mMaxLogoCount;

			if (mType == CarouselType::VERTICAL_WHEEL)
				speed *= 2;

			mCamOffset += (mPressedPoint.y() - y) / speed;
		}

		int itemCount = mEntries.size();

		if (mCamOffset < 0)
			mCamOffset += itemCount;
		else if (mCamOffset >= itemCount)
			mCamOffset = mCamOffset - (float)itemCount;

		int offset = (int)Math::round(mCamOffset);
		if (offset < 0)
			offset += (int)itemCount;
		else if (offset >= (int)itemCount)
			offset -= (int)itemCount;

		if (mCursor != offset)
		{
			float camOffset = mCamOffset;

			if (mLastCursor == offset)
				mLastCursor = -1;

			mCursor = offset;

			onCursorChanged(CursorState::CURSOR_STOPPED);
			stopAllAnimations();

			mCursor = offset;
			mCamOffset = camOffset;
		}

		mPressedPoint = Vector2i(x, y);
	}
}

bool CarouselComponent::onMouseWheel(int delta)
{
	listInput(-delta);
	mScrollVelocity = 0;
	return true;
}
