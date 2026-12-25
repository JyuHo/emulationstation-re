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

void CarouselComponent::onMouseMove(int x, int y)
{
	if (mPressedPoint.x() != -1 && mPressedPoint.y() != -1 && mWindow->hasMouseCapture(this))
	{
		mPressedCursor = -1;

		const bool isHorizontal = isHorizontalCarousel();
		const EsCarouselDrag drag = { isHorizontal ? mPressedPoint.x() - x : mPressedPoint.y() - y, isHorizontal ? mSize.x() : mSize.y(),
			mMaxLogoCount, mType == (isHorizontal ? CarouselType::HORIZONTAL_WHEEL : CarouselType::VERTICAL_WHEEL) };
		const int offset = es_carousel_drag(&drag, &mCamOffset, mEntries.size());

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
	mScroll.velocity = 0;
	return true;
}
