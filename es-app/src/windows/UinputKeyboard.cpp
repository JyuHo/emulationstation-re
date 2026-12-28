// The shortcuts of the emulators. Windows takes the keys without a virtual keyboard.
#include "UinputKeyboard.h"

#include "InputCodes.h"
#include "es_rust_windows_input.h"

#include <chrono>
#include <thread>

static void wait(int milliseconds)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

UinputKeyboard::~UinputKeyboard() = default;

bool UinputKeyboard::open()
{
	mFd = 0;
	return true;
}

void UinputKeyboard::press(int code)
{
	send(code, 1);
	wait(30);
	send(code, 0);
}

void UinputKeyboard::pressWithShift(int code)
{
	send(KEY_LEFTSHIFT, 1);
	wait(100);   // Qt shortcuts only see it if it is already down
	press(code);
	send(KEY_LEFTSHIFT, 0);
}

void UinputKeyboard::pressWithCtrl(int code)
{
	send(KEY_LEFTCTRL, 1);
	wait(100);
	press(code);
	send(KEY_LEFTCTRL, 0);
}

void UinputKeyboard::send(int code, int value)
{
	if (mFd >= 0)
		es_input_key(code, value != 0);
}
