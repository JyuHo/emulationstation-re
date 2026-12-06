#include "PadToKey.h"

#include <linux/input-event-codes.h>
#include <linux/uinput.h>
#include <unistd.h>

#include <cstring>

// Button events are followed by a SYN_REPORT so the kernel delivers them at
// once.
void PadToKey::emitMouseButton(int code, int value)
{
	if (mMouse < 0)
		return;

	input_event event;
	std::memset(&event, 0, sizeof(event));
	event.type = EV_KEY;
	event.code = code;
	event.value = value;
	write(mMouse, &event, sizeof(event));

	std::memset(&event, 0, sizeof(event));
	event.type = EV_SYN;
	event.code = SYN_REPORT;
	event.value = 0;
	write(mMouse, &event, sizeof(event));
}

// Relative motion is sent as one REL_X/REL_Y pair and a single sync event.
void PadToKey::emitMouseMove(int x, int y)
{
	if (mMouse < 0 || (x == 0 && y == 0))
		return;

	auto send = [this](int code, int value)
	{
		input_event event;
		std::memset(&event, 0, sizeof(event));
		event.type = EV_REL;
		event.code = code;
		event.value = value;
		write(mMouse, &event, sizeof(event));
	};

	if (x != 0)
		send(REL_X, x);
	if (y != 0)
		send(REL_Y, y);

	input_event sync;
	std::memset(&sync, 0, sizeof(sync));
	sync.type = EV_SYN;
	sync.code = SYN_REPORT;
	sync.value = 0;
	write(mMouse, &sync, sizeof(sync));
}

// Reference counts keep a button pressed while two actions share it.
void PadToKey::pressMouseButton(int code)
{
	int& refs = mMouseRefs[code];
	if (refs++ == 0)
		emitMouseButton(code, 1);
}

void PadToKey::releaseMouseButton(int code)
{
	auto it = mMouseRefs.find(code);
	if (it == mMouseRefs.end())
		return;

	if (--it->second <= 0)
	{
		emitMouseButton(code, 0);
		mMouseRefs.erase(it);
	}
}
