// TODO: the shortcuts of the emulators, once the games can be started on Windows
#include "UinputKeyboard.h"

UinputKeyboard::~UinputKeyboard() = default;

bool UinputKeyboard::open()
{
	return false;
}

void UinputKeyboard::press(int) {}

void UinputKeyboard::pressWithShift(int) {}

void UinputKeyboard::pressWithCtrl(int) {}

void UinputKeyboard::send(int, int) {}
