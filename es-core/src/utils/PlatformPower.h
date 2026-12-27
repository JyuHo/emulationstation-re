#pragma once
#ifndef ES_CORE_UTILS_PLATFORM_POWER_H
#define ES_CORE_UTILS_PLATFORM_POWER_H

namespace Utils
{
	namespace Platform
	{
		int runShutdownCommand();
		int runRestartCommand();

		// Replaces this ES by a new one, with the same arguments. Only returns if it fails, or on
		// Windows, where the new one is another process.
		void startAgain(char* argv[]);
	}   // namespace Platform
}   // namespace Utils

#endif   // ES_CORE_UTILS_PLATFORM_POWER_H
