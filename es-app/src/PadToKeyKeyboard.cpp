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
#include <set>

// Creates a uinput keyboard that exposes every key used by the configured
// actions. Without actions there is nothing to emit.
void PadToKey::openKeyboard()
{
	std::set<int> keys;
	for (const Pad& pad : mPads)
		for (const Action& action : pad.actions)
			keys.insert(action.keys.begin(), action.keys.end());

	if (keys.empty())
		return;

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

// Releases every key still held before destroying the virtual keyboard.
void PadToKey::closeKeyboard()
{
	if (mKeyboard < 0)
		return;

	for (const auto& [code, ref] : mKeyRefs)
	{
		if (ref > 0)
			emit(code, 0);
	}
	mKeyRefs.clear();

	ioctl(mKeyboard, UI_DEV_DESTROY);
	close(mKeyboard);
	mKeyboard = -1;
}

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
