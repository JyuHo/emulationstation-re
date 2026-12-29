#include "components/ClockComponent.h"

#include "Settings.h"
#include "es_rust_clock.h"
#include "utils/RustText.h"

#include <time.h>

namespace
{
	EsDate nowDate()
	{
		const time_t clockNow = time(0);
		const struct tm clockTstruct = *localtime(&clockNow);
		return { clockTstruct.tm_year, clockTstruct.tm_mon, clockTstruct.tm_mday, clockTstruct.tm_hour, clockTstruct.tm_min, clockTstruct.tm_sec };
	}
}   // namespace

ClockComponent::ClockComponent(Window* window)
    : TextComponent(window)
{
	mClockElapsed = 0;
}

void ClockComponent::update(int deltaTime)
{
	TextComponent::update(deltaTime);

	EsClockUpdate state = {};
	std::string clockBuf;
	es_clock_update(&mClockElapsed, deltaTime, Settings::getInstance()->getBool("DrawClock"), Settings::getInstance()->getBool("ClockMode12"), nowDate, &state, &clockBuf, Utils::RustText::append);

	setVisible(state.visible);
	if (!state.visible)
		return;

	if (state.hasText)
	{
		const float sx = mSize.x();

		mAutoCalcExtent.x() = 1;

		setText(clockBuf);

		if (mSize.x() != sx)
		{
			auto sz = mSize;
			mSize.x() = sx;
			setSize(sz);
		}
	}
}
