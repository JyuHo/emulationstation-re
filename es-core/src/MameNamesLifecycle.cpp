#include "MameNames.h"

// Singleton lifetime. The parser itself lives in MameNames.cpp; the device
// predicates live in MameNamesDevices.cpp.
MameNames* MameNames::sInstance = nullptr;

// Arcade ROM names and control types; device predicates are in
// MameNamesDevices.cpp.
void MameNames::init()
{
	if (!sInstance)
		sInstance = new MameNames();

}   // init

void MameNames::deinit()
{
	if (sInstance)
	{
		delete sInstance;
		sInstance = nullptr;
	}

}   // deinit

MameNames* MameNames::getInstance()
{
	if (!sInstance)
		sInstance = new MameNames();

	return sInstance;

}   // getInstance
