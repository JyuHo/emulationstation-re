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

// Creates the virtual mouse only when the profile uses a mouse stick or a
// BTN_* target.
void PadToKey::openMouse()
{
	bool needed = false;
	for (const Pad& pad : mPads)
	{
		if (pad.mouse.valid)
			needed = true;

		for (const Action& action : pad.actions)
			if (!action.mouseButtons.empty())
				needed = true;
	}

	if (!needed)
		return;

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

// Releases held buttons before removing the virtual mouse.
void PadToKey::closeMouse()
{
	if (mMouse < 0)
		return;

	for (const auto& [code, ref] : mMouseRefs)
	{
		if (ref > 0)
			emitMouseButton(code, 0);
	}
	mMouseRefs.clear();

	ioctl(mMouse, UI_DEV_DESTROY);
	close(mMouse);
	mMouse = -1;
}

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
