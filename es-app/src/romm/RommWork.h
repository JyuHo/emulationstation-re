#pragma once
#ifndef ES_APP_ROMM_ROMM_WORK_H
#define ES_APP_ROMM_ROMM_WORK_H

namespace Romm
{
	// The work of RomM in the background leaves the device to the rest (rust/es-utils/src/romm_work.rs)

	// For the thread that calls it. Nothing where it cannot be done
	void lowerThreadPriority();

	// The work waits while a game runs
	void setGameRunning(bool running);
}   // namespace Romm

#endif
