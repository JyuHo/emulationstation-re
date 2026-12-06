#include "PadToKey.h"

#include <linux/input-event-codes.h>
#include <linux/uinput.h>
#include <unistd.h>

#include <cstring>

void PadToKey::emit(int code, int value)
{
	if (mKeyboard < 0)
		return;

	input_event event;
	std::memset(&event, 0, sizeof(event));
	event.type = EV_KEY;
	event.code = code;
	event.value = value;
	write(mKeyboard, &event, sizeof(event));

	std::memset(&event, 0, sizeof(event));
	event.type = EV_SYN;
	event.code = SYN_REPORT;
	event.value = 0;
	write(mKeyboard, &event, sizeof(event));
}

void PadToKey::pressKey(int code)
{
	int& refs = mKeyRefs[code];
	if (refs++ == 0)
		emit(code, 1);
}

void PadToKey::releaseKey(int code)
{
	auto it = mKeyRefs.find(code);
	if (it == mKeyRefs.end())
		return;

	if (--it->second <= 0)
	{
		emit(code, 0);
		mKeyRefs.erase(it);
	}
}
