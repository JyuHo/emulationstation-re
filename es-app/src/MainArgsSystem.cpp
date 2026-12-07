// System options of the command line: the gamelist source, the debug switches, the kiosk and kid
// modes, and the help text. They only change settings, so they can be read in any order.
#include "MainInternal.h"

#include "EmulationStation.h"
#include "Settings.h"

#include <cstdlib>
#include <cstring>
#include <iostream>

bool parseSystemArgs(int argc, char* argv[])
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--gamelist-only") == 0)
			Settings::getInstance()->setBool("ParseGamelistOnly", true);
		else if (strcmp(argv[i], "--ignore-gamelist") == 0)
			Settings::getInstance()->setBool("IgnoreGamelist", true);
		else if (strcmp(argv[i], "--show-hidden-files") == 0)
			Settings::setShowHiddenFiles(true);
		else if (strcmp(argv[i], "--draw-framerate") == 0)
			Settings::getInstance()->setBool("DrawFramerate", true);
		else if (strcmp(argv[i], "--no-exit") == 0)
			Settings::getInstance()->setBool("ShowExit", false);
		else if (strcmp(argv[i], "--exit-on-reboot-required") == 0)
			Settings::getInstance()->setBool("ExitOnRebootRequired", true);
		else if (strcmp(argv[i], "--no-startup-game") == 0)
			enable_startup_game = false;
		else if (strcmp(argv[i], "--no-splash") == 0)
			Settings::getInstance()->setBool("SplashScreen", false);
		else if (strcmp(argv[i], "--debug") == 0)
		{
			Settings::getInstance()->setBool("Debug", true);
			Settings::getInstance()->setBool("HideConsole", false);
		}
		else if (strcmp(argv[i], "--force-kiosk") == 0)
			Settings::getInstance()->setBool("ForceKiosk", true);
		else if (strcmp(argv[i], "--force-kid") == 0)
			Settings::getInstance()->setBool("ForceKid", true);
		else if (strcmp(argv[i], "--force-disable-filters") == 0)
			Settings::getInstance()->setBool("ForceDisableFilters", true);
		else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
		{
			std::cout << "EmulationStation, a graphical front-end for ROM browsing.\n"
			             "Written by Alec \"Aloshi\" Lofquist.\n"
			             "Version "
			          << PROGRAM_VERSION_STRING << ", built " << PROGRAM_BUILT_STRING << "\n\n"
			          << "Command line arguments:\n"
			             "--resolution [width] [height]	try and force a particular resolution\n"
			             "--gamelist-only			skip automatic game search, only read from gamelist.xml\n"
			             "--ignore-gamelist		ignore the gamelist (useful for troubleshooting)\n"
			             "--draw-framerate		display the framerate\n"
			             "--no-exit			don't show the exit option in the menu\n"
			             "--no-splash			don't show the splash screen\n"
			             "--debug				more logging, show console on Windows\n"
			             "--windowed			not fullscreen, should be used with --resolution\n"
			             "--vsync [1/on or 0/off]		turn vsync on or off (default is on)\n"
			             "--max-vram [size]		Max VRAM to use in Mb before swapping. 0 for unlimited\n"
			             "--anti-aliasing [0, 2 or 4]	set MSAA anti-aliasing to disabled, 2x or 4x\n"
			             "--force-kid		Force the UI mode to be Kid\n"
			             "--force-kiosk		Force the UI mode to be Kiosk\n"
			             "--force-disable-filters		Force the UI to ignore applied filters in gamelist\n"
			             "--render-demo			open the rendering validation screen\n"
			             "--render-demo-capture [dir]	write one screenshot per render page and exit\n"
			             "--home [path]		Directory to use as home path\n"
			             "--help, -h			summon a sentient, angry tuba\n\n"
			             "--monitor [index]			monitor index\n\n"
			             "More information available in README.md.\n";
			return false;   // exit after printing help
		}
	}

	return true;
}
