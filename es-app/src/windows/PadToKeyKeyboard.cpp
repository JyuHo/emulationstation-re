// TODO: the keys of the .keys files, once the games can be started on Windows
#include "PadToKey.h"

void PadToKey::openKeyboard() {}

void PadToKey::closeKeyboard()
{
	mKeyRefs.clear();
}

void PadToKey::emit(int, int) {}
