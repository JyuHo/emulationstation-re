#pragma once
#ifndef ES_RUST_TESTS_OLD_ARGUMENTS_H
#define ES_RUST_TESTS_OLD_ARGUMENTS_H

// The reading of the command line, as it was in MainArgs.cpp and MainArgsSystem.cpp before Rust. The settings are kept
// as texts, and the messages are left out.

#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace Old
{
	using Changes = std::map<std::string, std::string>;

	class Settings
	{
	  public:
		static Settings* getInstance()
		{
			static Settings settings;
			return &settings;
		}
		void setBool(const std::string& name, bool value)
		{
			changes[name] = value ? "1" : "0";
		}
		void setInt(const std::string& name, int value)
		{
			changes[name] = std::to_string(value);
		}
		void setString(const std::string& name, const std::string& value)
		{
			changes[name] = value;
		}
		static void setShowHiddenFiles(bool value)
		{
			getInstance()->setBool("hidden files", value);
		}

		Changes changes;
	};

	inline std::string gPlayVideo;
	inline int gPlayVideoDuration = 0;
	inline bool gRenderDemo = false;
	inline std::string gRenderDemoCapture;
	inline bool enable_startup_game = true;

	inline int toInt(const char* value)
	{
		return static_cast<int>(std::strtol(value, nullptr, 10));   // NOLINT(bugprone-unchecked-string-to-number-conversion)
	}

	inline bool parseDisplayArgs(int argc, const char* const argv[])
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
					return false;
				}

				int antiAliasing = toInt(argv[i + 1]);
				if (antiAliasing != 0 && antiAliasing != 2 && antiAliasing != 4)
				{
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

	inline bool parseSystemArgs(int argc, const char* const argv[])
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
				return false;   // exit after printing help
			}
		}

		return true;
	}
}   // namespace Old

#endif   // ES_RUST_TESTS_OLD_ARGUMENTS_H
