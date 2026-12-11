#pragma once

#include <functional>
#ifndef ES_CORE_PLATFORM_H
#define ES_CORE_PLATFORM_H

#include <string>


class Window;

namespace Utils
{
	namespace Platform
	{
		enum QuitMode
		{
			QUIT = 0,
			RESTART = 1,
			SHUTDOWN = 2,
			REBOOT = 3,
			FAST_SHUTDOWN = 4,
			FAST_REBOOT = 5
		};

		class ProcessStartInfo
		{
		public:
			ProcessStartInfo();
			ProcessStartInfo(const std::string& cmd);

			int run() const;

			std::string command;			
			bool waitForExit;
			bool showWindow;
			Window* window;
			std::string stderrFilename;
			std::string stdoutFilename;

			// Polled while the process runs (waitForExit only): when it returns true, the process
			// and its children get SIGTERM, then SIGKILL 5 seconds later, and run() returns 0.
			std::function<bool()> stopRequested;

			// Polled every 50 ms while the process runs, just before stopRequested. The control
			// center uses it to watch the pads and show its menu over the game.
			std::function<void()> tick;

			// Set by run(): stops or resumes the game process tree. The control center pauses the
			// game while its menu is open so menu inputs cannot reach the game.
			mutable std::function<void(bool)> pauseProcess;

			// A token from the game command line (the ROM path). Some emulator wrappers
			// double-fork, so the process tree no longer reaches them when it is time to quit;
			// the processes whose command line contains this token are stopped too.
			std::string processMatch;

			// A unique value put in the game's environment by ES (ES_RE_LAUNCH_ID). It follows
			// the process through wrappers and double-forks, so the control center can pause the
			// emulator even when it is no longer in the shell's process tree.
			std::string launchId;

			// The command starts the emulator in the foreground (es-launcher): once it exits, the
			// processes it left behind get a second to end, then are stopped as on a quit, so they
			// cannot hold ES on the game's output. Commands of es_systems.cfg and ports scripts
			// may start the real game in the background and leave it off.
			bool endWithGame = false;
		};

		int quitES(QuitMode mode = QuitMode::QUIT);
		bool isFastShutdown();
		// Called once everything is shut down, when QuitMode::RESTART was asked: starts a new
		// instance in place of this process with the same arguments. Returns only on failure.
		void restartIfRequested(char* argv[]);
		void processQuitMode();

		struct BatteryInformation
		{
			BatteryInformation()
			{
				hasBattery = false;
				level = 0;
				isCharging = false;
			}

			bool hasBattery;
			int  level;
			bool isCharging;
		};

		BatteryInformation queryBatteryInformation();

		std::string queryIPAddress();
		std::string getArchString();
		unsigned long long getTotalSystemMemory();

		bool isBuildroot();
	}
}

#endif // ES_CORE_PLATFORM_H
