// Windows takes the moves without a virtual mouse: 0 says that they can be sent.
#include "PadToKey.h"

void PadToKey::openMouse()
{
	mMouse = 0;
}

void PadToKey::closeMouse()
{
	mMouse = -1;
}
