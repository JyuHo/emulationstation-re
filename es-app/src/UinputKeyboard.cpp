#include "UinputKeyboard.h"

#include "Log.h"
#include "es_rust.h"

#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <vector>

UinputKeyboard::~UinputKeyboard()
{
	if (mFd >= 0)
	{
		ioctl(mFd, UI_DEV_DESTROY);
		close(mFd);
	}
}

bool UinputKeyboard::open()
{
	mFd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (mFd < 0)
	{
		LOG(LogWarning) << "UinputKeyboard: cannot open /dev/uinput: " << std::strerror(errno);
		return false;
	}

	if (ioctl(mFd, UI_SET_EVBIT, EV_KEY) < 0)
	{
		LOG(LogWarning) << "UinputKeyboard: cannot enable keyboard events: " << std::strerror(errno);
		return false;
	}

	const size_t keyCount = es_uinput_key_bits(nullptr, 0);
	std::vector<int32_t> keys(keyCount);
	es_uinput_key_bits(keys.data(), keys.size());
	for (int32_t key : keys)
		ioctl(mFd, UI_SET_KEYBIT, key);

	uinput_setup setup;
	std::memset(&setup, 0, sizeof(setup));
	std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "EmulationStation-RE");
	setup.id.bustype = BUS_USB;
	setup.id.vendor = 0x1209;
	setup.id.product = 0x0003;
	setup.id.version = 1;

	if (ioctl(mFd, UI_DEV_SETUP, &setup) < 0 || ioctl(mFd, UI_DEV_CREATE) < 0)
	{
		LOG(LogWarning) << "UinputKeyboard: cannot create the virtual keyboard: " << std::strerror(errno);
		return false;
	}

	// let the compositor pick up the new device before the first key
	usleep(100000);
	return true;
}

void UinputKeyboard::press(int code)
{
	sendSteps(code, 0);
}

void UinputKeyboard::pressWithShift(int code)
{
	// Qt shortcuts only see the modifier if it is already down
	sendSteps(code, 1);
}

void UinputKeyboard::pressWithCtrl(int code)
{
	sendSteps(code, 2);
}

void UinputKeyboard::sendSteps(int code, int modifier)
{
	EsUinputStep steps[4];
	const size_t count = es_uinput_press_steps(code, modifier, steps, 4);
	for (size_t i = 0; i < count; ++i)
	{
		send(steps[i].code, steps[i].value);
		if (steps[i].delayUs > 0)
			usleep(steps[i].delayUs);
	}
}

void UinputKeyboard::send(int code, int value)
{
	if (mFd < 0)
		return;

	input_event event;
	std::memset(&event, 0, sizeof(event));
	event.type = EV_KEY;
	event.code = code;
	event.value = value;
	write(mFd, &event, sizeof(event));

	std::memset(&event, 0, sizeof(event));
	event.type = EV_SYN;
	event.code = SYN_REPORT;
	write(mFd, &event, sizeof(event));
}
