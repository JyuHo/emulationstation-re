// Gives the keys and the mouse to the game that has the focus.
#include "PadToKey.h"

#include "es_rust_windows_input.h"

void PadToKey::emit(int code, int value)
{
	if (mKeyboard >= 0)
		es_input_key(code, value != 0);
}

void PadToKey::emitMouseButton(int code, int value)
{
	if (mMouse >= 0)
		es_input_button(code, value != 0);
}

void PadToKey::emitMouseMove(int x, int y)
{
	if (mMouse >= 0 && (x != 0 || y != 0))
		es_input_move(x, y);
}
