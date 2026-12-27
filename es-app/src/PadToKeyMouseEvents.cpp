#include "PadToKey.h"

// Reference counts keep a button pressed while two actions share it.
void PadToKey::pressMouseButton(int code)
{
	int& refs = mMouseRefs[code];
	if (refs++ == 0)
		emitMouseButton(code, 1);
}

void PadToKey::releaseMouseButton(int code)
{
	auto it = mMouseRefs.find(code);
	if (it == mMouseRefs.end())
		return;

	if (--it->second <= 0)
	{
		emitMouseButton(code, 0);
		mMouseRefs.erase(it);
	}
}
