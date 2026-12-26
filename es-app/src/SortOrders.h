#pragma once
#ifndef ES_APP_SORT_ORDERS_H
#define ES_APP_SORT_ORDERS_H

#include <ctime>

// The order of the lists that have several rules. std::sort needs an order where an item is never before itself, nor
// before an item that is before it: with another one it can read out of the list.

// A save state in the window that shows them all
struct SaveStateOrder
{
	int emulator;         // 0 for the one that is used, then one number for each of the others
	bool isIncremental;   // sorted by date, else by slot
	std::time_t date;
	int slot;

	bool operator<(const SaveStateOrder& other) const
	{
		if (emulator != other.emulator)
			return emulator < other.emulator;
		if (isIncremental != other.isIncremental)
			return isIncremental;
		if (isIncremental && date != other.date)
			return date > other.date;   // the newest first
		return slot < other.slot;
	}
};

// A game of the NetPlay lobby: those that are the same file as here first, then those whose core is here
struct LobbyOrder
{
	bool isCrcValid;
	bool coreExists;

	bool operator<(const LobbyOrder& other) const
	{
		if (isCrcValid != other.isCrcValid)
			return isCrcValid;
		return coreExists && !other.coreExists;
	}
};

#endif   // ES_APP_SORT_ORDERS_H
