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

// Creates a uinput keyboard that exposes every key used by the configured
// actions.
void PadToKey::openKeyboard(const std::vector<int>& keys)
{
	mKeyboard = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (mKeyboard < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot open /dev/uinput: " << std::strerror(errno);
		return;
	}

	// EV_KEY is enough: the device only emits key presses and releases.
	if (ioctl(mKeyboard, UI_SET_EVBIT, EV_KEY) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot enable keyboard events: " << std::strerror(errno);
		close(mKeyboard);
		mKeyboard = -1;
		return;
	}

	for (int code : keys)
		ioctl(mKeyboard, UI_SET_KEYBIT, code);

	// A stable vendor/product pair lets udev recognize the virtual device.
	uinput_setup setup;
	std::memset(&setup, 0, sizeof(setup));
	std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "EmulationStation-RE PadToKey");
	setup.id.bustype = BUS_USB;
	setup.id.vendor = 0x1209;
	setup.id.product = 0x0001;
	setup.id.version = 1;

	if (ioctl(mKeyboard, UI_DEV_SETUP, &setup) < 0 || ioctl(mKeyboard, UI_DEV_CREATE) < 0)
	{
		LOG(LogWarning) << "PadToKey: cannot create the virtual keyboard: " << std::strerror(errno);
		ioctl(mKeyboard, UI_DEV_DESTROY);
		close(mKeyboard);
		mKeyboard = -1;
		return;
	}

	// Give userspace a moment to see the new input device before the first key.
	usleep(100000);
}

// The keys were released before: see stop().
void PadToKey::closeKeyboard()
{
	if (mKeyboard < 0)
		return;

	ioctl(mKeyboard, UI_DEV_DESTROY);
	close(mKeyboard);
	mKeyboard = -1;
}
