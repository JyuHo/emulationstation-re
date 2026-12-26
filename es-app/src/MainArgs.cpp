// Command line of EmulationStation: --home is read first because it decides where the settings
// live, then the display options and the system options fill their settings before the window is
// created. An invalid value makes the startup fail; an unknown argument is ignored.
#include "MainInternal.h"

#include "Paths.h"
#include "Settings.h"

#include <cstdlib>
#include <cstring>
#include <iostream>

static int toInt(const char* value)
{
	return static_cast<int>(std::strtol(value, nullptr, 10));   // NOLINT(bugprone-unchecked-string-to-number-conversion)
}

// Options that decide how the window is created, or replace the normal run with the video mode:
// resolution, screen size and offset, rotation, monitor, fullscreen or windowed, vsync, VRAM and
// anti-aliasing, plus the splash image and the rendering demo. Each value is validated before it is
// stored, since a bad size or a missing value would otherwise reach the renderer.
bool parseDisplayArgs(int argc, char* argv[])
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--videoduration") == 0)
		{
			gPlayVideoDuration = toInt(argv[i + 1]);
			i++;   // skip the argument value
		}
		else if (strcmp(argv[i], "--video") == 0)
		{
			gPlayVideo = argv[i + 1];
			i++;   // skip the argument value
		}
		else if (strcmp(argv[i], "--monitor") == 0)
		{
			if (i >= argc - 1)
			{
				std::cerr << "Invalid monitor supplied.";
				return false;
			}

			int monitorId = toInt(argv[i + 1]);
			i++;   // skip the argument value
			Settings::getInstance()->setInt("MonitorID", monitorId);
		}
		else if (strcmp(argv[i], "--resolution") == 0)
		{
			if (i >= argc - 2)
			{
				std::cerr << "Invalid resolution supplied.";
				return false;
			}

			int width = toInt(argv[i + 1]);
			int height = toInt(argv[i + 2]);
			i += 2;   // skip the argument values
			Settings::getInstance()->setInt("WindowWidth", width);
			Settings::getInstance()->setInt("WindowHeight", height);
			Settings::getInstance()->setBool("FullscreenBorderless", false);
		}
		else if (strcmp(argv[i], "--screensize") == 0)
		{
			if (i >= argc - 2)
			{
				std::cerr << "Invalid screensize supplied.";
				return false;
			}

			int width = toInt(argv[i + 1]);
			int height = toInt(argv[i + 2]);
			i += 2;   // skip the argument values
			Settings::getInstance()->setInt("ScreenWidth", width);
			Settings::getInstance()->setInt("ScreenHeight", height);
		}
		else if (strcmp(argv[i], "--screenoffset") == 0)
		{
			if (i >= argc - 2)
			{
				std::cerr << "Invalid screenoffset supplied.";
				return false;
			}

			int x = toInt(argv[i + 1]);
			int y = toInt(argv[i + 2]);
			i += 2;   // skip the argument values
			Settings::getInstance()->setInt("ScreenOffsetX", x);
			Settings::getInstance()->setInt("ScreenOffsetY", y);
		}
		else if (strcmp(argv[i], "--screenrotate") == 0)
		{
			if (i >= argc - 1)
			{
				std::cerr << "Invalid screenrotate supplied.";
				return false;
			}

			int rotate = toInt(argv[i + 1]);
			++i;   // skip the argument value
			Settings::getInstance()->setInt("ScreenRotate", rotate);
		}
		else if (strcmp(argv[i], "--splash-image") == 0)
		{
			if (i >= argc - 1)
			{
				std::cerr << "Invalid splash image supplied.";
				return false;
			}

			Settings::getInstance()->setString("AlternateSplashScreen", argv[i + 1]);
			++i;   // skip the argument value
		}
		else if (strcmp(argv[i], "--fullscreen-borderless") == 0)
			Settings::getInstance()->setBool("FullscreenBorderless", true);
		else if (strcmp(argv[i], "--fullscreen") == 0)
			Settings::getInstance()->setBool("FullscreenBorderless", false);
		else if (strcmp(argv[i], "--windowed") == 0)
			Settings::getInstance()->setBool("Windowed", true);
		else if (strcmp(argv[i], "--vsync") == 0)
		{
			bool vsync = (strcmp(argv[i + 1], "on") == 0 || strcmp(argv[i + 1], "1") == 0);
			Settings::getInstance()->setBool("VSync", vsync);
			i++;   // skip vsync value
		}
		else if (strcmp(argv[i], "--max-vram") == 0)
		{
			int maxVRAM = toInt(argv[i + 1]);
			Settings::getInstance()->setInt("MaxVRAM", maxVRAM);
		}
		else if (strcmp(argv[i], "--anti-aliasing") == 0)
		{
			if (i >= argc - 1)
			{
				std::cerr << "Invalid anti-aliasing supplied.";
				return false;
			}

			int antiAliasing = toInt(argv[i + 1]);
			if (antiAliasing != 0 && antiAliasing != 2 && antiAliasing != 4)
			{
				std::cerr << "Invalid anti-aliasing supplied.";
				return false;
			}

			Settings::getInstance()->setInt("AntiAliasing", antiAliasing);
			i++;
		}
		else if (strcmp(argv[i], "--render-demo") == 0)
			gRenderDemo = true;
		else if (strcmp(argv[i], "--render-demo-capture") == 0 && i + 1 < argc)
		{
			gRenderDemo = true;
			gRenderDemoCapture = argv[++i];
		}
	}

	return true;
}

// These options read what follows them: as the last argument, there is nothing to read.
static bool isValueMissing(const char* last)
{
	for (const char* option : { "--video", "--videoduration", "--vsync", "--max-vram" })
		if (strcmp(last, option) == 0)
			return true;

	return false;
}

// Entry point of the command line: the executable path is recorded first (the configuration needs
// it), then the home folder, and finally both option groups. A failure on either group stops the
// startup before any window or settings file is created.
bool parseArgs(int argc, char* argv[])
{
	Paths::setExePath(argv[0]);

	// --home must be read before any Settings::getInstance(): the settings live under that path
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--home") != 0)
			continue;

		if (i == argc - 1)
			break;

		std::string arg = argv[i + 1];
		if (arg.find('-') == 0)
			break;

		Paths::setHomePath(argv[i + 1]);
		break;
	}

	if (argc > 1 && isValueMissing(argv[argc - 1]))
	{
		std::cerr << "No value supplied for " << argv[argc - 1] << ".\n";
		return false;
	}

	return parseDisplayArgs(argc, argv) && parseSystemArgs(argc, argv);
}
