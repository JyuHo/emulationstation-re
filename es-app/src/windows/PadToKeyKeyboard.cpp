// Windows takes the keys without a virtual keyboard: 0 says that they can be sent.
#include "PadToKey.h"

void PadToKey::openKeyboard(const std::vector<int>&)
{
	mKeyboard = 0;
}

void PadToKey::closeKeyboard()
{
	mKeyboard = -1;
}
