#include "PadToKey.h"

#include "Log.h"

#include <linux/input-event-codes.h>
#include <linux/uinput.h>

#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

// Creates the virtual mouse, for a profile with a mouse stick or a BTN_* target.
void PadToKey::openMouse()
{
	mMouse = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (mMouse < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot open /dev/uinput for the mouse: " << std::strerror(errno);
		return;
	}

	if (ioctl(mMouse, UI_SET_EVBIT, EV_KEY) < 0 || ioctl(mMouse, UI_SET_EVBIT, EV_REL) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot enable mouse events: " << std::strerror(errno);
		close(mMouse);
		mMouse = -1;
		return;
	}

	// Buttons and relative axes are the only events the mouse emits.
	for (int code : { BTN_LEFT, BTN_RIGHT, BTN_MIDDLE })
		ioctl(mMouse, UI_SET_KEYBIT, code);

	for (int code : { REL_X, REL_Y })
		ioctl(mMouse, UI_SET_RELBIT, code);

	// A distinct product id keeps the mouse separate from the keyboard.
	uinput_setup setup;
	std::memset(&setup, 0, sizeof(setup));
	std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "EmulationStation-RE PadToKey Mouse");
	setup.id.bustype = BUS_USB;
	setup.id.vendor = 0x1209;
	setup.id.product = 0x0002;
	setup.id.version = 1;

	if (ioctl(mMouse, UI_DEV_SETUP, &setup) < 0 || ioctl(mMouse, UI_DEV_CREATE) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot create the virtual mouse: " << std::strerror(errno);
		ioctl(mMouse, UI_DEV_DESTROY);
		close(mMouse);
		mMouse = -1;
		return;
	}

	usleep(100000);
}

// The buttons were released before: see stop().
void PadToKey::closeMouse()
{
	if (mMouse < 0)
		return;

	ioctl(mMouse, UI_DEV_DESTROY);
	close(mMouse);
	mMouse = -1;
}
