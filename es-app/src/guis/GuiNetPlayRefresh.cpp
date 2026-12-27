#include "guis/GuiNetPlay.h"

#include <algorithm>

// A game of the local network answered after the others. It comes after those of the network: the cursor stays on its game
void GuiNetPlay::refreshList()
{
	const int cursor = mList->getCursorIndex();
	const int fromEnd = mList->size() - cursor;
	const bool isLan = cursor < mLanRows;

	mList->clear();
	populateList();
	mList->setCursorIndex(std::max(0, isLan ? cursor : mList->size() - fromEnd), true);
}
