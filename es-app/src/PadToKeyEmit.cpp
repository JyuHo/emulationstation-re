// Sends the keys and the mouse to the virtual devices of uinput.
#include "PadToKey.h"

#include <linux/input.h>

#include <unistd.h>

static void send(int device, int type, int code, int value)
{
	input_event event = {};
	event.type = type;
	event.code = code;
	event.value = value;
	write(device, &event, sizeof(event));
}

// The kernel delivers the events before it at once.
static void sendSync(int device)
{
	send(device, EV_SYN, SYN_REPORT, 0);
}

void PadToKey::emit(int code, int value)
{
	if (mKeyboard < 0)
		return;

	send(mKeyboard, EV_KEY, code, value);
	sendSync(mKeyboard);
}

void PadToKey::emitMouseButton(int code, int value)
{
	if (mMouse < 0)
		return;

	send(mMouse, EV_KEY, code, value);
	sendSync(mMouse);
}

// Relative motion is sent as one REL_X/REL_Y pair and a single sync event.
void PadToKey::emitMouseMove(int x, int y)
{
	if (mMouse < 0 || (x == 0 && y == 0))
		return;

	if (x != 0)
		send(mMouse, EV_REL, REL_X, x);
	if (y != 0)
		send(mMouse, EV_REL, REL_Y, y);
	sendSync(mMouse);
}
