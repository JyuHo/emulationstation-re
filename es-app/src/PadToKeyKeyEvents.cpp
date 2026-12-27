#include "PadToKey.h"

void PadToKey::pressKey(int code)
{
	int& refs = mKeyRefs[code];
	if (refs++ == 0)
		emit(code, 1);
}

void PadToKey::releaseKey(int code)
{
	auto it = mKeyRefs.find(code);
	if (it == mKeyRefs.end())
		return;

	if (--it->second <= 0)
	{
		emit(code, 0);
		mKeyRefs.erase(it);
	}
}
