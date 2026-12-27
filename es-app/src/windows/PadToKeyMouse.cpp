// TODO: the mouse of the .keys files, once the games can be started on Windows
#include "PadToKey.h"

void PadToKey::openMouse() {}

void PadToKey::closeMouse()
{
	mMouseRefs.clear();
}

void PadToKey::emitMouseButton(int, int) {}

void PadToKey::emitMouseMove(int, int) {}
