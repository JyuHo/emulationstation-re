// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "Check.h"
#include "Helpers.h"
#include "es-launcher/Launcher.h"
#include "util/EmulatorCommand.h"
#include "util/Gamepad.h"
#include "util/Files.h"
#include "util/IniFile.h"
#include "xemu/XemuEeprom.h"
#include "util/YamlFile.h"

#include <pugixml.hpp>
#include <sys/resource.h>

#include <algorithm>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <string>
#include <sys/resource.h>

using namespace tests;
using es::launcher::util::IniFile;
using es::launcher::util::YamlFile;

namespace
{
	// prepare() refuses to start the game
	bool refused(const LaunchContext& ctx)
	{
		try
		{
			Launch(ctx).prepare();
		}
		catch (const LaunchError&)
		{
			return true;
		}
		return false;
	}

	bool contains(const std::vector<std::string>& argv, std::string_view word)
	{
		return std::ranges::find(argv, word) != argv.end();
	}

	// What every launch of these tests shares: folders in a temporary directory, one pad
	LaunchContext makeContext(const fs::path& root, std::string emulator, std::string system, fs::path rom)
	{
		LaunchContext ctx;
		ctx.emulator = std::move(emulator);
		ctx.game.system = std::move(system);
		ctx.game.rom = std::move(rom);
		ctx.paths.bios = root / "bios";
		ctx.paths.saves = root / "saves";
		ctx.paths.screenshots = root / "shots";
		ctx.paths.cache = root / "cache";
		ctx.paths.emulatorConfigs = root / "emulators";
		ctx.architecture = Architecture::X86_64;
		ctx.controllers = { makePad(1, 0) };
		return ctx;
	}

	bool throwsLaunchError(LaunchContext ctx, ErrorCode code)
	{
		try
		{
			Launch(std::move(ctx)).prepare();
		}
		catch (const LaunchError& e)
		{
			return e.code() == code;
		}
		return false;
	}
}   // namespace

namespace
{
	// Stops the writing of the files after one byte, as a full disk does
	class FullDisk
	{
	  public:
		FullDisk()
		{
			getrlimit(RLIMIT_FSIZE, &mOld);
			mHandler = std::signal(SIGXFSZ, SIG_IGN);
			const rlimit limit{ 1, mOld.rlim_max };
			setrlimit(RLIMIT_FSIZE, &limit);
		}

		~FullDisk()
		{
			setrlimit(RLIMIT_FSIZE, &mOld);
			std::signal(SIGXFSZ, mHandler);
		}

	  private:
		rlimit mOld{};
		void (*mHandler)(int);
	};
}   // namespace

static void testWriteFile()
{
	TempDir tmp;
	const fs::path file = tmp.path / "new" / "a.ini";
	util::writeFileAtomically(file, "one");
	fs::create_symlink(file, tmp.path / "link");
	util::writeFileAtomically(tmp.path / "link", "good");
	CHECK(readFile(file) == "good");
	CHECK(fs::is_symlink(tmp.path / "link"));

	bool failed = false;
	try
	{
		const FullDisk full;
		util::writeFileAtomically(file, "new");
	}
	catch (const fs::filesystem_error&)
	{
		failed = true;
	}
	CHECK(failed);
	CHECK(readFile(file) == "good");
	CHECK(!fs::exists(tmp.path / "new" / "a.ini.tmp"));
}

// The EEPROM holds the key of the Xbox hard disk: it must survive when the disk is full
static void testXemuEepromOnFullDisk()
{
	TempDir tmp;
	const fs::path eeprom = tmp.path / "eeprom.bin";
	const std::string content(256, 'x');
	writeFile(eeprom, content);
	{
		const FullDisk full;
		CHECK(!xemu::patchEepromLanguage(eeprom, "fr"));
	}
	CHECK(readFile(eeprom) == content);
	CHECK(!fs::exists(tmp.path / "eeprom.bin.tmp"));
	CHECK(xemu::patchEepromLanguage(eeprom, "fr"));
	CHECK(readFile(eeprom).size() == 256);
}

static void testIniFile()
{
	IniFile ini = IniFile::parse("\xEF\xBB\xBF; header\n[Main]\nA = 1\nB=two words \n\n[GPU]\n# comment\nRenderer = OpenGL\n");
	CHECK(ini.get("Main", "A") == "1");
	CHECK(ini.get("Main", "B") == "two words");
	CHECK(ini.get("GPU", "Renderer") == "OpenGL");
	CHECK(!ini.get("GPU", "renderer"));   // case-sensitive
	CHECK(!ini.get("Nope", "A"));

	ini.set("Main", "C", "3");
	ini.set("GPU", "Renderer", "Vulkan");
	ini.set("New", "Key", "value");
	ini.remove("Main", "A");
	CHECK(ini.toString() == "; header\n\n[Main]\nB = two words\nC = 3\n\n[GPU]\n# comment\nRenderer = Vulkan\n\n[New]\nKey = value\n");

	ini.removeSection("GPU");
	CHECK(!ini.hasSection("GPU"));
	CHECK(ini.toString() == "; header\n\n[Main]\nB = two words\nC = 3\n\n[New]\nKey = value\n");

	TempDir tmp;
	ini.save(tmp.path / "sub" / "a.ini");
	CHECK(IniFile::load(tmp.path / "sub" / "a.ini").get("New", "Key") == "value");
	CHECK(!fs::exists(tmp.path / "sub" / "a.ini.tmp"));

	// keys outside any section stay at the top, even when added last (TOML)
	IniFile toml = IniFile::parse("[Emu]\nDirectBoot = true\n");
	toml.set("", "LimitFPS", "true");
	CHECK(toml.toString() == "LimitFPS = true\n\n[Emu]\nDirectBoot = true\n");
}

static void testGamepad()
{
	using namespace es::launcher::util;

	Controller pad = makePad(1, 0);
	CHECK(hotkeyControl(pad) == PadControl::Guide);
	CHECK(padControl("b") == PadControl::South);
	CHECK(padControl("a") == PadControl::East);
	CHECK(!padControl("joystick1up"));

	std::string line = gameControllerConfig({ pad });
	CHECK(line.starts_with("030000005e0400008e02000010010000,Xbox 360 Controller,platform:Linux,"));
	CHECK(line.find(",a:b1,") != std::string::npos);   // ES b is SDL a
	CHECK(line.find(",b:b0,") != std::string::npos);
	CHECK(line.find(",dpup:h0.1,") != std::string::npos);
	CHECK(line.find(",dpleft:h0.8,") != std::string::npos);
	CHECK(line.find(",lefty:a1,") != std::string::npos);
	CHECK(line.find(",lefttrigger:a2,") != std::string::npos);
	CHECK(line.find(",guide:b8,") != std::string::npos);
	CHECK(line.ends_with(","));

	// the hotkey on select: no guide, and select is the hotkey
	pad.inputs["hotkey"] = pad.inputs["select"];
	pad.name = "Pad, with a comma";
	CHECK(hotkeyControl(pad) == PadControl::Back);
	line = gameControllerConfig({ pad, makePad(2, 1) });
	CHECK(line.find("guide:b6") == std::string::npos);
	CHECK(line.find(",back:b6,") != std::string::npos);
	CHECK(line.find("Pad. with a comma,") != std::string::npos);
	CHECK(std::ranges::count(line, '\n') == 1);

	// keyboard keys mean nothing to SDL's gamepads
	Controller keyboard;
	keyboard.guid = "keyboard";
	keyboard.inputs = { { "a", { InputBinding::Type::Key, 97, 1 } } };
	CHECK(gameControllerConfig({ keyboard }) == "keyboard,,platform:Linux,");

	// the CRC of the name (characters 4 to 7) is left out
	CHECK(guidWithoutCrc("0300ABCD4C050000CE0D000011810000") == "030000004c050000ce0d000011810000");
	CHECK(guidWithoutCrc("keyboard") == "keyboard");

	// the emulator reads the pads through evdev, as ES, with ES's mapping
	{
		Command padCmd;
		unsetenv("SDL_JOYSTICK_HIDAPI");
		unsetenv("SDL_JOYSTICK_HIDAPI_PS4");
		setPadEnvironment(padCmd, { makePad(1, 0) });
		CHECK(padCmd.env["SDL_JOYSTICK_HIDAPI"] == "0");
		CHECK(padCmd.env["SDL_GAMECONTROLLERCONFIG"].starts_with("030000005e0400008e02000010010000,"));
		// Cemu enables the PlayStation drivers with SDL_SetHint(): the families must be off too
		CHECK(padCmd.env["SDL_JOYSTICK_HIDAPI_PS4"] == "0");
		CHECK(padCmd.env["SDL_JOYSTICK_HIDAPI_PS5"] == "0");
		CHECK(padCmd.env["SDL_JOYSTICK_HIDAPI_XBOX_360"] == "0");

		// a family variable of the environment of ES wins, as the global one
		setenv("SDL_JOYSTICK_HIDAPI_PS4", "1", 1);
		Command familyCmd;
		setPadEnvironment(familyCmd, { makePad(1, 0) });
		CHECK(!familyCmd.env.contains("SDL_JOYSTICK_HIDAPI_PS4"));
		CHECK(familyCmd.env["SDL_JOYSTICK_HIDAPI_PS5"] == "0");
		unsetenv("SDL_JOYSTICK_HIDAPI_PS4");

		// a global variable set to 0 disables the families too
		setenv("SDL_JOYSTICK_HIDAPI", "0", 1);
		Command zeroCmd;
		setPadEnvironment(zeroCmd, { makePad(1, 0) });
		CHECK(zeroCmd.env["SDL_JOYSTICK_HIDAPI"] == "0");
		CHECK(zeroCmd.env["SDL_JOYSTICK_HIDAPI_PS4"] == "0");
		unsetenv("SDL_JOYSTICK_HIDAPI");

		// the variable of the environment of ES wins
		setenv("SDL_JOYSTICK_HIDAPI", "1", 1);
		Command userCmd;
		setPadEnvironment(userCmd, { makePad(1, 0) });
		CHECK(!userCmd.env.contains("SDL_JOYSTICK_HIDAPI"));
		CHECK(!userCmd.env.contains("SDL_JOYSTICK_HIDAPI_PS4"));
		unsetenv("SDL_JOYSTICK_HIDAPI");
	}

	// a Flatpak gets the environment as options, before the application id
	Command cmd;
	cmd.argv = { "/usr/bin/flatpak", "run", "--filesystem=/roms", "org.ppsspp.PPSSPP", "game.iso" };
	cmd.env = { { "XDG_CONFIG_HOME", "/cfg" } };
	forwardEnvironment(cmd);
	CHECK((cmd.argv == std::vector<std::string>{ "/usr/bin/flatpak", "run", "--filesystem=/roms", "--env=XDG_CONFIG_HOME=/cfg", "org.ppsspp.PPSSPP", "game.iso" }));

	cmd.argv = { "/usr/bin/ppsspp", "game.iso" };
	forwardEnvironment(cmd);
	CHECK(cmd.argv.size() == 2);
}

static void testRegistry()
{
	for (const char* name : { "duckstation", "pcsx2", "ppsspp", "dolphin", "azahar", "cemu", "xemu", "xbased", "xenia-edge" })
		CHECK(Registry::instance().contains(name));
}

static void testDuckStation()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "duckstation-qt", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "duckstation", "psx", "/roms/psx/Crash Bandicoot (USA).chd");
	ctx.controllers = { makePad(1, 0), makePad(2, 1) };
	ctx.settings = Settings({}, {
	                                { "duckstation_gfxbackend", "Vulkan" },
	                                { "duckstation_antialiasing", "4-ssaa" },
	                                { "duckstation_overclock", "200" },
	                                { "duckstation_cd_speed", "4" },
	                                { "duckstation_Controller1", "AnalogController" },
	                                { "duckstation_Controller2", "GunCon" },
	                                { "duckstation_threadedpresentation", "true" },
	                            },
	    {});

	// no BIOS: the player is told
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));

	writeFile(tmp.path / "bios" / "SCPH5501.BIN", "");
	writeFile(tmp.path / "bios" / "scph5502.bin", "");

	fs::path data = tmp.path / "emulators" / "duckstation" / "duckstation";
	writeFile(data / "settings.ini", "[Main]\nPlayerOwn = yes\n[Pad5]\nType = AnalogController\n");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == false);
	CHECK(cmd.argv.front() == (tmp.path / "bin" / "duckstation-qt").string());
	CHECK(contains(cmd.argv, "-batch"));
	CHECK(cmd.argv[cmd.argv.size() - 2] == "--");
	CHECK(cmd.argv.back() == "/roms/psx/Crash Bandicoot (USA).chd");
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "duckstation").string());
	CHECK(cmd.env["SDL_GAMECONTROLLERCONFIG"].starts_with("030000005e0400008e02000010010000,"));

	IniFile ini = IniFile::load(data / "settings.ini");
	CHECK(ini.get("Main", "PlayerOwn") == "yes");
	// no desktop-shortcut or update dialog over the game
	CHECK(ini.get("Main", "NoDesktopFile") == "true");
	CHECK(ini.get("AutoUpdater", "CheckAtStartup") == "false");
	CHECK(ini.get("BIOS", "SearchDirectory") == (tmp.path / "bios").string());
	CHECK(ini.get("BIOS", "PathNTSCU") == "SCPH5501.BIN");
	CHECK(ini.get("BIOS", "PathPAL") == "scph5502.bin");
	CHECK(!ini.get("BIOS", "PathNTSCJ"));
	CHECK(ini.get("GPU", "Renderer") == "Vulkan");
	CHECK(ini.get("GPU", "Multisamples") == "4");
	CHECK(ini.get("GPU", "PerSampleShading") == "true");
	CHECK(ini.get("GPU", "ThreadedPresentation") == "true");
	CHECK(ini.get("CPU", "OverclockEnable") == "true");
	CHECK(ini.get("CPU", "OverclockNumerator") == "200");
	CHECK(ini.get("CPU", "OverclockDenominator") == "100");
	CHECK(ini.get("CDROM", "ReadSpeedup") == "4");
	CHECK(ini.get("CDROM", "SeekSpeedup") == "4");
	CHECK(ini.get("MemoryCards", "Directory") == (tmp.path / "saves" / "psx").string());
	CHECK(ini.get("Pad1", "Type") == "AnalogController");
	CHECK(ini.get("Pad1", "Cross") == "SDL-0/A");
	CHECK(ini.get("Pad1", "LUp") == "SDL-0/-LeftY");
	CHECK(ini.get("Pad2", "Type") == "GunCon");
	CHECK(ini.get("Pad5", "Type") == "None");   // no phantom pad
	CHECK(ini.get("Hotkeys", "PowerOff") == "SDL-0/Guide & SDL-0/Start");
	CHECK(ini.get("Hotkeys", "OpenPauseMenu") == "SDL-0/Guide & SDL-0/A");
	CHECK(fs::is_directory(tmp.path / "saves" / "psx"));

	// an .m3u is rewritten with absolute paths
	writeFile(tmp.path / "roms" / "FF7.m3u", "FF7 (Disc 1).chd\n\n# comment\nFF7 (Disc 2).chd\n");
	ctx.game.rom = tmp.path / "roms" / "FF7.m3u";
	cmd = Launch(ctx).prepare();
	fs::path m3u = tmp.path / "emulators" / "duckstation" / "m3u" / "FF7.m3u";
	CHECK(cmd.argv.back() == m3u.string());
	CHECK(readFile(m3u) == (tmp.path / "roms" / "FF7 (Disc 1).chd").string() + "\n" + (tmp.path / "roms" / "FF7 (Disc 2).chd").string() + "\n");

	// The bundled standalone set gives the external overlay its PNG, but not over a stretched picture
	CHECK(cmd.bezelOverlay.empty());
	writeFile(tmp.path / "deco" / "default_standalone" / "systems" / "psx.png", "");
	ctx.paths.decorations = { tmp.path / "deco" };
	ctx.settings = Settings({}, {}, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay == tmp.path / "deco" / "default_standalone" / "systems" / "psx.png");
	ctx.settings = Settings({}, { { "duckstation_stretch", "1" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay.empty());
	ctx.settings = Settings({}, { { "bezel", "none" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay.empty());

	// without DuckStation
	writeFile(tmp.path / "bin" / "duckstation-qt", "", false);
	fs::permissions(tmp.path / "bin" / "duckstation-qt", fs::perms::owner_read);
	CHECK(throwsLaunchError(ctx, ErrorCode::EmulatorMissing));
}

static void testPcsx2()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "pcsx2-qt", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "pcsx2", "ps2", "/roms/ps2/Okami.iso");
	ctx.controllers = { makePad(1, 0), makePad(2, 1), makePad(3, 2) };
	ctx.settings = Settings({}, { { "pcsx2_multitap", "4" } }, {});

	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));   // no BIOS

	// a small file is not a BIOS
	writeFile(tmp.path / "bios" / "ps2" / "readme.bin", "x");
	writeFile(tmp.path / "bios" / "ps2" / "scph39001.bin", "");
	fs::resize_file(tmp.path / "bios" / "ps2" / "scph39001.bin", 4 * 1024 * 1024);

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == false);
	CHECK(cmd.argv.front() == (tmp.path / "bin" / "pcsx2-qt").string());
	CHECK(contains(cmd.argv, "-nogui"));
	CHECK(cmd.argv.back() == "/roms/ps2/Okami.iso");
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "pcsx2").string());

	IniFile ini = IniFile::load(tmp.path / "emulators" / "pcsx2" / "PCSX2" / "inis" / "PCSX2.ini");
	CHECK(ini.get("Folders", "Bios") == (tmp.path / "bios" / "ps2").string());
	CHECK(ini.get("Filenames", "BIOS") == "scph39001.bin");
	CHECK(ini.get("AutoUpdater", "CheckAtStartup") == "false");
	CHECK(ini.get("UI", "SetupWizardIncomplete") == "false");
	CHECK(ini.get("Pad", "MultitapPort1") == "true");
	CHECK(ini.get("Pad", "MultitapPort2") == "false");
	// players 2 and 3 are on the multitap of port 1: pads 3 and 4
	CHECK(ini.get("Pad1", "Cross") == "SDL-0/FaceSouth");
	CHECK(!ini.hasSection("Pad2"));
	CHECK(ini.get("Pad3", "Cross") == "SDL-1/FaceSouth");
	CHECK(ini.get("Pad4", "Cross") == "SDL-2/FaceSouth");
	CHECK(ini.get("Hotkeys", "ShutdownVM") == "SDL-0/Guide & SDL-0/Start");
	CHECK(!ini.get("Hotkeys", "Rewind"));
	CHECK(ini.get("EmuCore", "EnableFastBoot") == "true");
	CHECK(cmd.bezelOverlay.empty());

	// the triggers brake and accelerate, and the buttons still work; the next game gets L2 and R2 back
	const fs::path file = tmp.path / "emulators" / "pcsx2" / "PCSX2" / "inis" / "PCSX2.ini";
	CHECK(ini.get("Pad1", "L2") == "SDL-0/+LeftTrigger");
	ctx.settings = Settings({}, { { "pcsx2_triggersdriving", "square_cross" } }, {});
	Launch(ctx).prepare();
	const std::string text = readFile(file);
	CHECK(text.find("Cross = SDL-0/FaceSouth\n") != std::string::npos);
	CHECK(text.find("Cross = SDL-0/+RightTrigger\n") != std::string::npos);
	CHECK(text.find("\nL2 = ") == std::string::npos);
	ctx.settings = Settings({}, {}, {});
	Launch(ctx).prepare();
	CHECK(readFile(file).find("Cross = SDL-0/+RightTrigger") == std::string::npos);
	CHECK(IniFile::load(file).get("Pad1", "L2") == "SDL-0/+LeftTrigger");

	// without a pad, the keyboard chords follow Batocera
	ctx.controllers.clear();
	Launch(ctx).prepare();
	ini = IniFile::load(tmp.path / "emulators" / "pcsx2" / "PCSX2" / "inis" / "PCSX2.ini");
	CHECK(ini.get("Hotkeys", "ShutdownVM") == "Keyboard/Alt & Keyboard/F4");
	CHECK(ini.get("Hotkeys", "ToggleFrameLimit") == "Keyboard/Shift & Keyboard/F4");
	CHECK(ini.get("Hotkeys", "OpenPauseMenu") == "Keyboard/Escape");

	// A standalone decoration set gives the external overlay its PNG.
	writeFile(tmp.path / "deco" / "thebezelproject" / "systems" / "ps2.png", "");
	ctx.paths.decorations = { tmp.path / "deco" };
	ctx.settings = Settings({}, { { "bezel", "thebezelproject" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay == tmp.path / "deco" / "thebezelproject" / "systems" / "ps2.png");

	// AUTO prefers the bundled standalone set, then The Bezel Project.
	writeFile(tmp.path / "deco" / "default_standalone" / "systems" / "ps2.png", "");
	ctx.settings = Settings({}, {}, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay == tmp.path / "deco" / "default_standalone" / "systems" / "ps2.png");

	// "Full boot" of ES's menu shows the BIOS intro
	ctx.settings = Settings({}, { { "fullboot", "1" } }, {});
	Launch(ctx).prepare();
	ini = IniFile::load(tmp.path / "emulators" / "pcsx2" / "PCSX2" / "inis" / "PCSX2.ini");
	CHECK(ini.get("EmuCore", "EnableFastBoot") == "false");

	// PCSX2 is x86_64 only
	ctx.architecture = Architecture::AArch64;
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));
}

static void testPpsspp()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "ppsspp", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "ppsspp", "psp", "/roms/psp/Patapon.iso");
	ctx.settings = Settings({ { "gfxbackend", "vulkan" }, { "retroachievements", "1" }, { "retroachievements.username", "jyu" },
	                            { "retroachievements.token", "secret" } },
	    { { "ppsspp.Graphics.FrameRate", "60" } }, {});

	fs::path system = tmp.path / "emulators" / "ppsspp" / "ppsspp" / "PSP" / "SYSTEM";
	writeFile(system / "controls.ini", "[ControlMapping]\nCross = 1-52\nRapid Fire = 1-60\n");
	// a save folder the player already has stays where it is
	fs::create_directories(tmp.path / "emulators" / "ppsspp" / "ppsspp" / "PSP" / "PPSSPP_STATE");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == false);
	CHECK(cmd.argv.front() == (tmp.path / "bin" / "ppsspp").string());
	CHECK(cmd.argv[1] == "/roms/psp/Patapon.iso");
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "ppsspp").string());

	IniFile ini = IniFile::load(system / "ppsspp.ini");
	CHECK(ini.get("Graphics", "GraphicsBackend") == "VULKAN");
	CHECK(ini.get("Graphics", "FrameRate") == "60");
	CHECK(ini.get("SystemParam", "NickName") == "jyu");
	CHECK(ini.get("Achievements", "AchievementsEnable") == "True");
	CHECK(readFile(system / "ppsspp_retroachievements.dat") == "secret");

	IniFile controls = IniFile::load(system / "controls.ini");
	CHECK(controls.get("ControlMapping", "Cross") == "10-189");
	CHECK(controls.get("ControlMapping", "Circle") == "10-190");
	CHECK(controls.get("ControlMapping", "Rapid Fire") == "1-60");
	CHECK(controls.get("ControlMapping", "An.Up") == "10-4003");
	CHECK(controls.get("ControlMapping", "Exit App") == "10-4:10-197");

	fs::path psp = system.parent_path();
	CHECK(fs::is_symlink(psp / "SAVEDATA"));
	CHECK(fs::read_symlink(psp / "SAVEDATA") == tmp.path / "saves" / "psp" / "SAVEDATA");
	CHECK(fs::is_directory(tmp.path / "saves" / "psp" / "SAVEDATA"));
	CHECK(!fs::is_symlink(psp / "PPSSPP_STATE"));
}

static void testDolphin()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "dolphin-emu", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "dolphin", "gamecube", "/roms/gamecube/Pikmin.rvz");
	ctx.controllers = { makePad(1, 3), makePad(2, 1) };   // the same pad twice
	ctx.controllers[0].inputs["hotkey"] = ctx.controllers[0].inputs["select"];

	fs::path user = tmp.path / "emulators" / "dolphin";
	writeFile(user / "Config" / "Dolphin.ini", "[General]\nAutoIncrementSlot = True\n[Interface]\nThemeName = Clean\n");
	writeFile(user / "Config" / "GFX.ini", "[Enhancements]\nPostProcessingShader = user-shader\n");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == false);
	CHECK(cmd.argv.front() == (tmp.path / "bin" / "dolphin-emu").string());
	CHECK(contains(cmd.argv, "-b"));
	CHECK(contains(cmd.argv, user.string()));
	CHECK(!contains(cmd.argv, "-C"));
	CHECK(cmd.argv[cmd.argv.size() - 2] == "-e");
	CHECK(cmd.argv.back() == "/roms/gamecube/Pikmin.rvz");

	IniFile dolphin = IniFile::load(user / "Config" / "Dolphin.ini");
	CHECK(dolphin.get("Interface", "ThemeName") == "Clean");
	CHECK(dolphin.get("Core", "GFXBackend") == "OGL");
	CHECK(dolphin.get("Core", "SIDevice0") == "6");
	CHECK(dolphin.get("Core", "SkipIPL") == "True");
	CHECK(cmd.bezelOverlay.empty());

	IniFile pads = IniFile::load(user / "Config" / "GCPadNew.ini");
	// player 1 has the higher device index: SDL opened it second
	CHECK(pads.get("GCPad1", "Device") == "SDL/1/Xbox 360 Controller");
	CHECK(pads.get("GCPad2", "Device") == "SDL/0/Xbox 360 Controller");
	CHECK(pads.get("GCPad1", "Buttons/A") == "`Button E`");
	CHECK(pads.get("GCPad1", "Main Stick/Up") == "`Left Y+`");
	CHECK(!pads.hasSection("GCPad3"));

	IniFile hotkeys = IniFile::load(user / "Config" / "Hotkeys.ini");
	CHECK(hotkeys.get("Hotkeys", "Device") == "SDL/1/Xbox 360 Controller");
	CHECK(hotkeys.get("Hotkeys", "General/Exit") == "@(`Back`+`Start`)");
	// incremental save states by default: save to an empty or the oldest slot, load the newest
	CHECK(hotkeys.get("Hotkeys", "Other State Hotkeys/Save Oldest State").has_value());
	CHECK(hotkeys.get("Hotkeys", "Load Last State/Load State Last 1").has_value());
	CHECK(!hotkeys.get("Hotkeys", "Save State/Save to Selected Slot"));
	CHECK(!dolphin.get("General", "AutoIncrementSlot"));
	CHECK(!fs::exists(user / "Config" / "WiimoteNew.ini"));

	// Unset keeps the user's own post-processing shader.
	IniFile gfx = IniFile::load(user / "Config" / "GFX.ini");
	CHECK(gfx.get("Enhancements", "PostProcessingShader") == "user-shader");
	CHECK(gfx.get("Enhancements", "MaxAnisotropy") == "-1");   // Game Default

	// Built-in post-processing shaders are copied into the Dolphin user dir.
	ctx.settings = Settings({}, { { "dolphin_shaderset", "scanlines" } }, {});
	Launch(ctx).prepare();
	gfx = IniFile::load(user / "Config" / "GFX.ini");
	CHECK(gfx.get("Enhancements", "PostProcessingShader") == "es-scanlines");
	CHECK(fs::exists(user / "Shaders" / "es-scanlines.glsl"));

	ctx.settings = Settings({}, { { "dolphin_shaderset", "crt" } }, {});
	Launch(ctx).prepare();

	// Without incremental save states, both hotkeys use the selected slot.
	ctx.settings = Settings({ { "incrementalsavestates", "0" } }, {}, {});
	Launch(ctx).prepare();
	hotkeys = IniFile::load(user / "Config" / "Hotkeys.ini");
	CHECK(hotkeys.get("Hotkeys", "Save State/Save to Selected Slot").has_value());
	CHECK(hotkeys.get("Hotkeys", "Load State/Load from Selected Slot").has_value());
	CHECK(!hotkeys.get("Hotkeys", "Other State Hotkeys/Save Oldest State"));
	gfx = IniFile::load(user / "Config" / "GFX.ini");
	CHECK(gfx.get("Enhancements", "PostProcessingShader") == "es-crt");
	CHECK(fs::exists(user / "Shaders" / "es-crt.glsl"));

	ctx.settings = Settings({}, { { "dolphin_shaderset", "none" } }, {});
	Launch(ctx).prepare();
	gfx = IniFile::load(user / "Config" / "GFX.ini");
	CHECK(!gfx.get("Enhancements", "PostProcessingShader").has_value());

	// A standalone decoration set gives the external overlay its PNG.
	writeFile(tmp.path / "deco" / "thebezelproject" / "systems" / "gamecube.png", "");
	ctx.paths.decorations = { tmp.path / "deco" };
	ctx.settings = Settings({}, { { "bezel", "thebezelproject" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay == tmp.path / "deco" / "thebezelproject" / "systems" / "gamecube.png");

	CHECK(fs::read_symlink(user / "GC") == tmp.path / "saves" / "gamecube" / "GC");
	CHECK(fs::read_symlink(user / "Wii") == tmp.path / "saves" / "wii" / "Wii");

	// the Wii: emulated Wii Remotes, no GameCube pad, its own settings on the command line
	ctx.game.system = "wii";
	ctx.game.rom = "/roms/wii/Zelda.rvz";
	ctx.settings = Settings({}, { { "controller_mode", "in" }, { "tv_mode", "1" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(contains(cmd.argv, "SYSCONF.IPL.AR=1"));

	// The Bezel Project has no Wii assets: the bundled standalone bezel is used instead.
	writeFile(tmp.path / "deco" / "default_standalone" / "systems" / "wii.png", "");
	ctx.settings = Settings({}, { { "bezel", "thebezelproject" }, { "controller_mode", "in" }, { "tv_mode", "1" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay == tmp.path / "deco" / "default_standalone" / "systems" / "wii.png");

	// A set the player chose with only a default.png keeps its own bezel on every system.
	writeFile(tmp.path / "deco" / "MyBezels" / "default.png", "");
	ctx.settings = Settings({}, { { "bezel", "MyBezels" }, { "controller_mode", "in" }, { "tv_mode", "1" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.bezelOverlay == tmp.path / "deco" / "MyBezels" / "default.png");

	IniFile wiimotes = IniFile::load(user / "Config" / "WiimoteNew.ini");
	CHECK(wiimotes.get("Wiimote1", "Source") == "1");
	CHECK(wiimotes.get("Wiimote1", "Extension") == "Nunchuk");
	CHECK(wiimotes.get("Wiimote1", "Nunchuk/Stick/Up") == "`Left Y+`");
	CHECK(wiimotes.get("Wiimote1", "IR/Up") == "`Right Y+`");
	CHECK(wiimotes.get("Wiimote3", "Source") == "0");
	dolphin = IniFile::load(user / "Config" / "Dolphin.ini");
	CHECK(dolphin.get("Core", "SIDevice0") == "0");

	// a saved Dolphin profile overrides the generated pad mapping
	writeFile(user / "Profiles" / "GCPad" / "My Pad.ini",
	    "[Profile]\n"
	    "Device = evdev/0/Xbox 360 Controller\n"
	    "Buttons/A = `Button S`\n"
	    "Main Stick/Up = `Left Y-`\n"
	    "IMUAccelerometer/Up = `evdev/0/Xbox 360 Controller Motion Sensors:Accel Y+`\n"
	    "Profile = My Pad.ini\n");
	ctx.game.system = "gamecube";
	ctx.game.rom = "/roms/gamecube/Pikmin.rvz";
	ctx.settings = Settings({}, { { "use_pad_profiles", "1" } }, {});
	Launch(ctx).prepare();
	pads = IniFile::load(user / "Config" / "GCPadNew.ini");
	CHECK(pads.get("GCPad1", "Device") == "SDL/1/Xbox 360 Controller");
	CHECK(pads.get("GCPad1", "Buttons/A") == "`Button S`");
	CHECK(pads.get("GCPad1", "Main Stick/Up") == "`Left Y-`");
	CHECK(pads.get("GCPad1", "Profile") == "My Pad.ini");
	CHECK(pads.get("GCPad1", "IMUAccelerometer/Up") == "`SDL/1/Xbox 360 Controller Motion Sensors:Accel Y+`");
	CHECK(pads.get("GCPad2", "Device") == "SDL/0/Xbox 360 Controller");

	// a GameCube emulator does not run PlayStation games
	ctx.game.system = "psx";
	CHECK(throwsLaunchError(ctx, ErrorCode::InvalidConfiguration));
}

static void testXemu()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "xemu", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "xemu", "xbox", "/roms/xbox/Halo \"CE\".iso");
	ctx.screenWidth = 1920;
	ctx.screenHeight = 1080;

	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));   // no BIOS
	writeFile(tmp.path / "bios" / "mcpx_1.0.bin", "");
	writeFile(tmp.path / "bios" / "Complex_4627.bin", "");
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));   // no hard disk
	writeFile(tmp.path / "bios" / "xbox_hdd.qcow2", "disk");

	fs::path config = tmp.path / "emulators" / "xemu" / "xemu.toml";
	writeFile(config, "[input.bindings]\nport3 = \"old\"\n\n[general]\nuser_setting = true\n");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK((cmd.argv == std::vector<std::string>{ (tmp.path / "bin" / "xemu").string(), "-config_path", config.string() }));
	CHECK(readFile(tmp.path / "saves" / "xbox" / "xbox_hdd.qcow2") == "disk");
	CHECK(cmd.env["LC_NUMERIC"] == "C");

	IniFile toml = IniFile::load(config);
	CHECK(toml.get("general", "user_setting") == "true");
	CHECK(toml.get("sys.files", "dvd_path") == "\"/roms/xbox/Halo \\\"CE\\\".iso\"");
	CHECK(toml.get("sys.files", "bootrom_path") == "\"" + (tmp.path / "bios" / "mcpx_1.0.bin").string() + "\"");
	CHECK(toml.get("display", "filtering") == "\"linear\"");
	CHECK(toml.get("display.window", "fullscreen_exclusive") == "false");
	CHECK(toml.get("display.ui", "show_menubar") == "false");
	CHECK(toml.get("display.window", "startup_size") == "\"1920x1080\"");
	CHECK(toml.get("input.bindings", "port1") == "\"030000005e0400008e02000010010000\"");
	CHECK(!toml.get("input.bindings", "port3"));

	// the player's disk is never replaced
	writeFile(tmp.path / "saves" / "xbox" / "xbox_hdd.qcow2", "mine");
	Launch(ctx).prepare();
	CHECK(readFile(tmp.path / "saves" / "xbox" / "xbox_hdd.qcow2") == "mine");

	// display, BIOS and EEPROM language options
	writeFile(tmp.path / "bios" / "Complex_4627v1.03.bin", "");
	writeFile(tmp.path / "bios" / "Cerbios.bin", "");
	fs::path eeprom = tmp.path / "saves" / "xbox" / "xemu_eeprom.bin";
	writeFile(eeprom, std::string(256, '\0'));
	ctx.settings = Settings({}, {
	                                { "xemu_filtering", "nearest" },
	                                { "xemu_fullscreen_exclusive", "true" },
	                                { "xemu_show_menubar", "true" },
	                                { "xemu_bios", "Cerbios.bin" },
	                                { "xemu_language", "fr" },
	                            },
	    {});

	Launch launch(ctx);
	launch.prepare();
	launch.finish();

	toml = IniFile::load(config);
	CHECK(toml.get("display", "filtering") == "\"nearest\"");
	CHECK(toml.get("display.window", "fullscreen_exclusive") == "true");
	CHECK(toml.get("display.ui", "show_menubar") == "true");
	CHECK(toml.get("sys.files", "flashrom_path") == "\"" + (tmp.path / "bios" / "Cerbios.bin").string() + "\"");

	std::string content = readFile(eeprom);
	CHECK(content.size() == 256);
	auto le32 = [&content](std::size_t offset)
	{
		return static_cast<std::uint32_t>(static_cast<unsigned char>(content[offset])) |
		    (static_cast<std::uint32_t>(static_cast<unsigned char>(content[offset + 1])) << 8) |
		    (static_cast<std::uint32_t>(static_cast<unsigned char>(content[offset + 2])) << 16) |
		    (static_cast<std::uint32_t>(static_cast<unsigned char>(content[offset + 3])) << 24);
	};
	CHECK(le32(0x90) == 4);   // French
	std::uint32_t high = 0;
	std::uint32_t low = 0;
	for (std::size_t offset = 0x64; offset < 0x64 + 0x5C; offset += 4)
	{
		const std::uint32_t value = le32(offset);
		const std::uint64_t sum = (static_cast<std::uint64_t>(high) << 32) | low;
		high = static_cast<std::uint32_t>((sum + value) >> 32);
		low += value;
	}
	CHECK(le32(0x60) == ~(high + low));

	// xemu creates the EEPROM on the first launch: cleanup localizes the next one
	fs::remove(eeprom);
	Launch first(ctx);
	first.prepare();
	writeFile(eeprom, std::string(256, '\0'));
	first.finish();
	content = readFile(eeprom);
	CHECK(content.size() == 256);
	CHECK(static_cast<unsigned char>(content[0x90]) == 4);

	ctx.architecture = Architecture::AArch64;
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));
}

// The image of the hard disk does not fit: nothing of it stays, and the next launch copies it whole
static void testXemuDiskOnFullDisk()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "xemu", "#!/bin/sh\n", true);
	for (const char* rom : { "mcpx_1.0.bin", "Complex_4627.bin" })
		writeFile(tmp.path / "bios" / rom, "");
	const std::string image(100000, 'x');
	writeFile(tmp.path / "bios" / "xbox_hdd.qcow2", image);
	const LaunchContext ctx = makeContext(tmp.path, "xemu", "xbox", "/roms/xbox/Halo.iso");
	const fs::path saves = tmp.path / "saves" / "xbox";

	// a limit on the size of the files stops the copy in the middle, as a full disk does
	rlimit usual{};
	CHECK(getrlimit(RLIMIT_FSIZE, &usual) == 0);
	const rlimit small{ .rlim_cur = 50000, .rlim_max = usual.rlim_max };
	auto* const handler = std::signal(SIGXFSZ, SIG_IGN);
	CHECK(setrlimit(RLIMIT_FSIZE, &small) == 0);
	const bool isRefused = throwsLaunchError(ctx, ErrorCode::InvalidConfiguration);
	CHECK(setrlimit(RLIMIT_FSIZE, &usual) == 0);
	std::signal(SIGXFSZ, handler);

	CHECK(isRefused);
	CHECK(fs::is_empty(saves));
	Launch(ctx).prepare();
	CHECK(readFile(saves / "xbox_hdd.qcow2") == image);
	CHECK(!fs::exists(saves / "xbox_hdd.qcow2.tmp"));
}

static void testXbased()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	const fs::path home = tmp.path / "emulators" / "xbased";
	const fs::path config = home / "xbased" / "xbased.ini";
	const fs::path disk = tmp.path / "saves" / "xbox" / "xbased";
	LaunchContext ctx = makeContext(tmp.path, "xbased", "xbox", "/roms/xbox/Halo.iso");
	CHECK(throwsLaunchError(ctx, ErrorCode::EmulatorMissing));

	// a first game, without any file of the console
	const std::string program = (tmp.path / "bin" / "xbased").string();
	writeFile(program, "#!/bin/sh\n", true);
	ctx.controllers = { makePad(1, 1), makePad(2, 0) };
	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK((cmd.argv == std::vector<std::string>{ program, "/roms/xbox/Halo.iso", "fullscreen=1" }));
	CHECK(cmd.env["XDG_DATA_HOME"] == home.string());
	CHECK(cmd.env.contains("SDL_GAMECONTROLLERCONFIG"));
	CHECK(fs::is_directory(disk));
	const std::string pads = "pad.p1=pad2\npad.p2=pad1\npad.p3=auto\npad.p4=auto\n";
	CHECK(readFile(config) == "hdd=" + disk.string() + "\n" + pads);

	// what the player set in the menus of xbased stays, with the keys that are there several times
	writeFile(config, "# mine\n\nmod=60 fps\nmod=Widescreen\nhdd=/old\n# pad.p1=keyboard\npad.p1 = keyboard\npad.p2=wheel1\npad.p3=pad3\nscale=3");
	ctx.controllers = { makePad(1, 0) };
	ctx.settings = Settings({}, { { "xbased_scale", "2" }, { "xbased_aspect", "16:9" }, { "xbased_vsync", "auto" }, { "xbased_language", "4" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK((cmd.argv == std::vector<std::string>{ program, "/roms/xbox/Halo.iso", "fullscreen=1", "scale=2", "aspect=16:9", "lang=4" }));
	CHECK(readFile(config) == "# mine\n\nmod=60 fps\nmod=Widescreen\nhdd=" + disk.string() + "\n# pad.p1=keyboard\npad.p1=pad1\npad.p2=wheel1\npad.p3=auto\nscale=3\npad.p4=auto\n");

	// it only opens four pads
	ctx.controllers = { makePad(1, 4) };
	Launch(ctx).prepare();
	CHECK(readFile(config).contains("\npad.p1=auto\n"));

	ctx.architecture = Architecture::AArch64;
	CHECK(Launch(ctx).prepare().argv.front() == program);
}

static void testXenia()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "xenia_edge", "#!/bin/sh\n", true);

	// a playlist names the game, relative to itself
	writeFile(tmp.path / "roms" / "Game.xbox360", "/Game/default.xex\n");
	writeFile(tmp.path / "roms" / "Game" / "default.xex", "");

	LaunchContext ctx = makeContext(tmp.path, "xenia-edge", "xbox360", tmp.path / "roms" / "Game.xbox360");
	ctx.settings = Settings({}, { { "xenia_edge_resolution_scale", "2" } }, {});

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.argv.size() == 2);
	CHECK(cmd.argv[1] == (tmp.path / "roms" / "Game" / "default.xex").string());
	CHECK(cmd.env["XDG_DATA_HOME"] == (tmp.path / "emulators" / "xenia-edge").string());

	IniFile toml = IniFile::load(tmp.path / "emulators" / "xenia-edge" / "Xenia" / "xenia-edge.config.toml");
	CHECK(toml.get("GPU", "draw_resolution_scale_x") == "2");
	CHECK(toml.get("GPU.Debug", "texture_cache_memory_limit_hard") == "768");
	CHECK(toml.get("Storage", "content_root") == "\"" + (tmp.path / "saves" / "xbox360").string() + "\"");
	CHECK(toml.get("HID", "hid") == "\"sdl\"");

	// a playlist naming nothing that exists
	writeFile(tmp.path / "roms" / "Gone.xbox360", "Gone/default.xex\n");
	ctx.game.rom = tmp.path / "roms" / "Gone.xbox360";
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));
}

static void testAzahar()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "azahar", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "azahar", "3ds", "/roms/3ds/Zelda.3ds");
	ctx.settings = Settings({}, { { "azahar_screen_layout", "1-true" } }, {});

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.argv.back() == "/roms/3ds/Zelda.3ds");
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "azahar").string());
	CHECK(cmd.env["XDG_DATA_HOME"] == (tmp.path / "saves" / "3ds").string());

	IniFile ini = IniFile::load(tmp.path / "emulators" / "azahar" / "azahar-emu" / "qt-config.ini");
	CHECK(ini.get("Layout", "layout_option") == "1");
	CHECK(ini.get("Layout", "swap_screen") == "true");
	CHECK(ini.get("Layout", "swap_screen\\default") == "false");
	CHECK(ini.get("Shortcuts\\Main Window\\Quick Load", "KeySeq") == "Ctrl+F2");
	CHECK(ini.get("Shortcuts\\Main Window\\Load from Newest Non-Quicksave Slot", "KeySeq") == "Ctrl+V");
	CHECK(ini.get("Controls", "profiles\\size") == "1");
	std::string guid = "guid:030000005e0400008e02000010010000,port:0,engine:sdl";
	CHECK(ini.get("Controls", "profiles\\1\\button_a") == "\"button:0," + guid + "\"");
	CHECK(ini.get("Controls", "profiles\\1\\button_up") == "\"hat:0,direction:up," + guid + "\"");
	CHECK(ini.get("Controls", "profiles\\1\\button_zl") == "\"axis:2,direction:+,threshold:0.5," + guid + "\"");
	CHECK(ini.get("Controls", "profiles\\1\\circle_pad") == "\"axis_x:0,axis_y:1," + guid + "\"");
	CHECK(ini.get("Controls", "profiles\\1\\c_stick") == "\"\"");   // the test pad has no right stick
}

static void testCemu()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "cemu", "#!/bin/sh\n", true);
	writeFile(tmp.path / "bios" / "cemu" / "keys.txt", "keys");
	writeFile(tmp.path / "roms" / "Zelda" / "code" / "U-King.rpx", "");
	writeFile(tmp.path / "roms" / "Zelda" / "content" / "data.bin", "");

	LaunchContext ctx = makeContext(tmp.path, "cemu", "wiiu", tmp.path / "roms" / "Zelda");
	ctx.controllers = { makePad(1, 1), makePad(2, 0) };
	ctx.settings = Settings({}, { { "cemu_vk_barriers", "false" } }, {});

	fs::path config = tmp.path / "emulators" / "cemu" / "Cemu";
	writeFile(config / "settings.xml", "<?xml version=\"1.0\"?>\n<content><GamePaths><Entry>/elsewhere</Entry></GamePaths><Graphic><api>0</api><Shaders>x</Shaders></Graphic></content>\n");
	writeFile(config / "controllerProfiles" / "controller5.xml", "old");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.argv.back() == (tmp.path / "roms" / "Zelda" / "code" / "U-King.rpx").string());
	CHECK(contains(cmd.argv, "-f"));

	pugi::xml_document settings;
	CHECK(settings.load_file((config / "settings.xml").c_str()));
	pugi::xml_node content = settings.child("content");
	CHECK(std::string(content.child("mlc_path").text().get()) == (tmp.path / "saves" / "wiiu" / "mlc01").string());
	CHECK(std::string(content.child("Graphic").child("api").text().get()) == "1");
	CHECK(std::string(content.child("Graphic").child("vkAccurateBarriers").text().get()) == "false");
	CHECK(std::string(content.child("Graphic").child("Shaders").text().get()) == "x");   // kept
	CHECK(std::distance(content.child("GamePaths").children("Entry").begin(), content.child("GamePaths").children("Entry").end()) == 2);

	pugi::xml_document pad;
	CHECK(pad.load_file((config / "controllerProfiles" / "controller0.xml").c_str()));
	CHECK(std::string(pad.child("emulated_controller").child("type").text().get()) == "Wii U GamePad");
	// player 1 has the higher index of two identical pads: the second of that GUID
	CHECK(std::string(pad.child("emulated_controller").child("controller").child("uuid").text().get()) == "1_030000005e0400008e02000010010000");
	pad.load_file((config / "controllerProfiles" / "controller1.xml").c_str());
	CHECK(std::string(pad.child("emulated_controller").child("type").text().get()) == "Wii U Pro Controller");
	CHECK(!fs::exists(config / "controllerProfiles" / "controller5.xml"));

	CHECK(fs::read_symlink(tmp.path / "saves" / "wiiu" / "Cemu" / "keys.txt") == tmp.path / "bios" / "cemu" / "keys.txt");
}

static void testYamlFile()
{
	YamlFile yaml = YamlFile::parse(
	    "Core:\n"
	    "  PPU Decoder: Recompiler (LLVM)\n"
	    "  Libraries Control: []\n"
	    "  List:\n"
	    "    - one\n"
	    "    - two: 2\n"
	    "      three: 3\n"
	    "  Seq at key indent:\n"
	    "  - a\n"
	    "Video:\n"
	    "  Renderer: Vulkan\n"
	    "  Vulkan:\n"
	    "    Adapter: \"My GPU: fast\"\n"
	    "VFS:\n"
	    "  /dev_hdd0/: /old/\n"
	    "  Enable: true\n"
	    "Empty:\n");
	CHECK(yaml.get({ "Core", "PPU Decoder" }) == "Recompiler (LLVM)");
	CHECK(yaml.get({ "Video", "Vulkan", "Adapter" }) == "My GPU: fast");
	CHECK(!yaml.get({ "Core", "List" }));   // kept as written
	CHECK((yaml.keys({ "VFS" }) == std::vector<std::string>{ "/dev_hdd0/", "Enable" }));

	yaml.set({ "Video", "Renderer" }, "OpenGL");
	yaml.set({ "Video", "Handler" }, "Null");
	yaml.set({ "Video", "Empty" }, "");
	yaml.set({ "Audio", "Master Volume" }, 100);
	yaml.set({ "Audio", "Enabled" }, true);
	yaml.remove({ "VFS", "/dev_hdd0/" });
	CHECK(yaml.toString() ==
	    "Core:\n"
	    "  PPU Decoder: Recompiler (LLVM)\n"
	    "  Libraries Control: []\n"
	    "  List:\n"
	    "    - one\n"
	    "    - two: 2\n"
	    "      three: 3\n"
	    "  Seq at key indent:\n"
	    "  - a\n"
	    "Video:\n"
	    "  Renderer: OpenGL\n"
	    "  Vulkan:\n"
	    "    Adapter: \"My GPU: fast\"\n"
	    "  Handler: \"Null\"\n"
	    "  Empty: \"\"\n"
	    "VFS:\n"
	    "  Enable: true\n"
	    "Empty:\n"
	    "Audio:\n"
	    "  Master Volume: 100\n"
	    "  Enabled: true\n");

	// a re-read gives the same file
	CHECK(YamlFile::parse(yaml.toString()).toString() == yaml.toString());
	CHECK(YamlFile::quote("a \"b\"") == "a \"b\"");
	CHECK(YamlFile::quote("\"b\"") == "\"\\\"b\\\"\"");
	CHECK(YamlFile::quote("true") == "\"true\"");
}

static void testCommandBefore()
{
	Command cmd;
	cmd.argv = { "rpcs3", "game" };
	cmd.env = { { "A", "1" } };
	cmd.before = { { "rpcs3", "--installfw", "x" } };
	CHECK(cmd.toShellLine() == "{ A='1' 'rpcs3' '--installfw' 'x' ; A='1' 'rpcs3' 'game' ; }");
	cmd.workingDirectory = "/tmp";
	CHECK(cmd.toShellLine() == "cd '/tmp' && { A='1' 'rpcs3' '--installfw' 'x' ; A='1' 'rpcs3' 'game' ; }");
}

static void testRpcs3()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "rpcs3", "#!/bin/sh\n", true);
	writeFile(tmp.path / "roms" / "Demon.ps3" / "PS3_GAME" / "USRDIR" / "EBOOT.BIN", "");

	LaunchContext ctx = makeContext(tmp.path, "rpcs3", "ps3", tmp.path / "roms" / "Demon.ps3");
	ctx.controllers = { makePad(1, 0), makePad(2, 1) };
	ctx.settings = Settings({}, { { "rpcs3_framelimit", "45" }, { "rpcs3_shadermode", "Shader Recompiler" } }, {});

	// no firmware installed nor to install
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));

	writeFile(tmp.path / "bios" / "PS3UPDAT.PUP", "pup");
	fs::path config = tmp.path / "emulators" / "rpcs3" / "rpcs3";
	writeFile(config / "config.yml", "Core:\n  PPU Decoder: Interpreter\n  Libraries Control: []\nVideo:\n  VSync: true\nVFS:\n  /dev_hdd0/: /old/\n  Enable /host_root/: false\n");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK((cmd.argv == std::vector<std::string>{ (tmp.path / "bin" / "rpcs3").string(), (tmp.path / "roms" / "Demon.ps3" / "PS3_GAME" / "USRDIR" / "EBOOT.BIN").string(), "--no-gui" }));
	CHECK(cmd.before.size() == 1);
	CHECK((cmd.before[0] == std::vector<std::string>{ (tmp.path / "bin" / "rpcs3").string(), "--headless", "--installfw", (tmp.path / "bios" / "PS3UPDAT.PUP").string() }));
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "rpcs3").string());
	CHECK(fs::is_directory(tmp.path / "saves" / "ps3" / "dev_hdd0"));

	YamlFile yaml = YamlFile::load(config / "config.yml");
	CHECK(yaml.get({ "Core", "PPU Decoder" }) == "Recompiler (LLVM)");
	CHECK(yaml.toString().find("Libraries Control: []") != std::string::npos);   // kept
	CHECK(yaml.get({ "Video", "Frame limit" }) == "Off");
	CHECK(yaml.get({ "Video", "Second Frame Limit" }) == "45");
	CHECK(yaml.get({ "Video", "Shader Mode" }) == "Legacy Recompiler (single-threaded)");
	CHECK(!yaml.get({ "Video", "VSync" }));
	CHECK((yaml.keys({ "VFS" }) == std::vector<std::string>{ "Enable /host_root/" }));
	CHECK(yaml.get({ "Miscellaneous", "Exit RPCS3 when process finishes" }) == "true");

	YamlFile vfs = YamlFile::load(config / "vfs.yml");
	CHECK(vfs.get({ "/dev_hdd0/" }) == (tmp.path / "saves" / "ps3" / "dev_hdd0").string() + "/");
	CHECK(vfs.get({ "/dev_usb***/", "/dev_usb000", "Path" }) == "$(EmulatorDir)dev_usb000/");

	YamlFile input = YamlFile::load(config / "input_configs" / "global" / "Default.yml");
	CHECK(input.get({ "Player 1 Input", "Handler" }) == "SDL");
	CHECK(input.get({ "Player 1 Input", "Device" }) == "Xbox 360 Controller 1");
	CHECK(input.get({ "Player 2 Input", "Device" }) == "Xbox 360 Controller 2");
	CHECK(input.get({ "Player 1 Input", "Config", "Cross" }) == "South");
	CHECK(input.get({ "Player 1 Input", "Config", "Motion Sensor G", "Axis" }) == "RY");

	// per-controller handler and rumble options
	ctx.controllers[0].guid = "030000004c050000cc09000011810000";   // DualShock 4
	ctx.settings = Settings({}, { { "rpcs3_controller1", "Sony" }, { "rpcs3_rumble1", "0" } }, {});
	Launch(ctx).prepare();
	input = YamlFile::load(config / "input_configs" / "global" / "Default.yml");
	CHECK(input.get({ "Player 1 Input", "Handler" }) == "DualShock 4");
	CHECK(input.get({ "Player 1 Input", "Device" }) == "DS4 Pad #1");
	CHECK(input.get({ "Player 1 Input", "Config", "Large Vibration Motor Multiplier" }) == "0");
	ctx.controllers[0].guid = "030000005e0400008e02000010010000";

	IniFile gui = IniFile::load(config / "GuiConfigs" / "CurrentSettings.ini");
	CHECK(gui.get("main_window", "infoBoxEnabledWelcome") == "false");

	// installed firmware: no install step; a .psn file names a game installed on dev_hdd0
	writeFile(config / "dev_flash" / "vsh" / "etc" / "version.txt", "release:04.92\n");
	writeFile(tmp.path / "saves" / "ps3" / "dev_hdd0" / "game" / "NPUB30001" / "USRDIR" / "EBOOT.BIN", "");
	writeFile(tmp.path / "roms" / "Flower.psn", "npub30001\n");
	ctx.game.rom = tmp.path / "roms" / "Flower.psn";
	ctx.settings = Settings({}, { { "rpcs3_gui", "1" } }, {});
	cmd = Launch(ctx).prepare();
	CHECK(cmd.before.empty());
	CHECK(cmd.argv.back() == (tmp.path / "saves" / "ps3" / "dev_hdd0" / "game" / "NPUB30001" / "USRDIR" / "EBOOT.BIN").string());

	// a game that is not there
	ctx.game.rom = tmp.path / "roms" / "Missing.ps3";
	CHECK(throwsLaunchError(ctx, ErrorCode::BadArguments));

	ctx.architecture = Architecture::AArch64;
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));
}

static void testEden()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "eden", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "eden", "switch", "/roms/switch/Zelda.nsp");
	ctx.controllers = { makePad(1, 1), makePad(2, 0) };
	ctx.controllers[0].guid = "03001234"
	                          "5e0400008e02000010010000";   // a name CRC, as SDL 3 makes them

	// no keys
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));
	writeFile(tmp.path / "bios" / "switch" / "prod.keys", "keys");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == false);   // Eden quits on hotkey + Start itself
	CHECK((std::vector<std::string>(cmd.argv.end() - 3, cmd.argv.end()) == std::vector<std::string>{ "-f", "-g", "/roms/switch/Zelda.nsp" }));
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "eden").string());
	CHECK(cmd.env["XDG_DATA_HOME"] == (tmp.path / "saves" / "switch").string());
	CHECK(fs::read_symlink(tmp.path / "saves" / "switch" / "eden" / "keys") == tmp.path / "bios" / "switch");

	IniFile ini = IniFile::load(tmp.path / "emulators" / "eden" / "eden" / "qt-config.ini");
	CHECK(ini.get("Renderer", "backend") == "1");
	CHECK(ini.get("Renderer", "backend\\default") == "false");
	CHECK(ini.get("UI", "fullscreen") == "true");
	CHECK(ini.get("UI", "Shortcuts\\Main%20Window\\Exit%20Eden\\Controller_KeySeq") == "Home+Plus");
	CHECK(ini.get("UI", "Shortcuts\\Main%20Window\\Continue\\Pause%20Emulation\\Controller_KeySeq") == "Home+B");
	CHECK(ini.get("UI", "Shortcuts\\Main%20Window\\Fullscreen\\Controller_KeySeq") == "");

	// the CRC is not part of Eden's GUID; player 1 is the second pad of that GUID
	std::string pad1 = "engine:sdl,port:1,guid:030000005e0400008e02000010010000";
	std::string pad2 = "engine:sdl,port:0,guid:030000005e0400008e02000010010000";
	CHECK(ini.get("Controls", "player_0_connected") == "true");
	CHECK(ini.get("Controls", "player_0_button_a") == "\"" + pad1 + ",button:0\"");
	CHECK(ini.get("Controls", "player_0_button_dup") == "\"" + pad1 + ",hat:0,direction:up\"");
	CHECK(ini.get("Controls", "player_0_button_zl") == "\"" + pad1 + ",axis:2,threshold:0.500000,invert:+\"");
	CHECK(ini.get("Controls", "player_0_button_home") == "\"" + pad1 + ",button:8\"");
	CHECK(ini.get("Controls", "player_0_lstick") == "\"" + pad1 + ",axis_x:0,axis_y:1,offset_x:0.000000,offset_y:0.000000,invert_x:+,invert_y:+,deadzone:0.150000,range:1.000000\"");
	CHECK(ini.get("Controls", "player_1_button_b") == "\"" + pad2 + ",button:1\"");
	CHECK(ini.get("Controls", "player_2_connected") == "false");
	CHECK(ini.get("Controls", "player_0_vibration_enabled") == "true");

	ctx.settings = Settings({}, { { "eden_rumble", "false" } }, {});
	Launch(ctx).prepare();
	ini = IniFile::load(tmp.path / "emulators" / "eden" / "eden" / "qt-config.ini");
	CHECK(ini.get("Controls", "player_0_vibration_enabled") == "false");
	CHECK(ini.get("Controls", "player_1_vibration_enabled") == "false");

	// hotkey on select: the shortcuts use Minus, Home stays unbound
	ctx.controllers[0].inputs["hotkey"] = ctx.controllers[0].inputs["select"];
	Launch(ctx).prepare();
	ini = IniFile::load(tmp.path / "emulators" / "eden" / "eden" / "qt-config.ini");
	CHECK(ini.get("UI", "Shortcuts\\Main%20Window\\Exit%20Eden\\Controller_KeySeq") == "Minus+Plus");
	CHECK(ini.get("Controls", "player_0_button_home") == "\"\"");
}

static void testFritchii()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "lichii", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "fritchii", "switch2", "/roms/switch2/Zelda.nsp");
	ctx.controllers = { makePad(1, 1), makePad(2, 0) };
	ctx.controllers[0].guid = "03001234"
	                          "5e0400008e02000010010000";   // a name CRC, as SDL 3 makes them

	// no keys
	CHECK(throwsLaunchError(ctx, ErrorCode::Generic));
	writeFile(tmp.path / "bios" / "switch" / "prod.keys", "keys");

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == false);   // Fritchii quits on hotkey + Start itself
	CHECK((std::vector<std::string>(cmd.argv.end() - 3, cmd.argv.end()) == std::vector<std::string>{ "-f", "-g", "/roms/switch2/Zelda.nsp" }));
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "fritchii").string());
	CHECK(cmd.env["XDG_DATA_HOME"] == (tmp.path / "saves" / "switch2").string());
	CHECK(fs::read_symlink(tmp.path / "saves" / "switch2" / "fritchii" / "keys") == tmp.path / "bios" / "switch");

	IniFile ini = IniFile::load(tmp.path / "emulators" / "fritchii" / "fritchii" / "qt-config.ini");
	CHECK(ini.get("Renderer", "backend") == "1");
	CHECK(ini.get("Renderer", "backend\\default") == "false");
	CHECK(ini.get("UI", "fullscreen") == "true");
	CHECK(ini.get("UI", "Shortcuts\\Main%20Window\\Exit%20Eglantine\\Controller_KeySeq") == "Home+Plus");
	CHECK(ini.get("UI", "Shortcuts\\Main%20Window\\Continue\\Pause%20Emulation\\Controller_KeySeq") == "Home+B");
	CHECK(ini.get("", "Screenshots\\screenshot_path") == (tmp.path / "shots").string());

	// the CRC is not part of Fritchii's GUID; player 1 is the second pad of that GUID
	std::string pad1 = "engine:sdl,port:1,guid:030000005e0400008e02000010010000";
	std::string pad2 = "engine:sdl,port:0,guid:030000005e0400008e02000010010000";
	CHECK(ini.get("Controls", "player_0_connected") == "true");
	CHECK(ini.get("Controls", "player_0_button_a") == "\"" + pad1 + ",button:0\"");
	CHECK(ini.get("Controls", "player_0_button_dup") == "\"" + pad1 + ",hat:0,direction:up\"");
	CHECK(ini.get("Controls", "player_0_button_zl") == "\"" + pad1 + ",axis:2,threshold:0.500000,invert:+\"");
	CHECK(ini.get("Controls", "player_0_button_home") == "\"" + pad1 + ",button:8\"");
	CHECK(ini.get("Controls", "player_0_lstick") == "\"" + pad1 + ",axis_x:0,axis_y:1,offset_x:0.000000,offset_y:0.000000,invert_x:+,invert_y:+,deadzone:0.150000,range:1.000000\"");
	CHECK(ini.get("Controls", "player_1_button_b") == "\"" + pad2 + ",button:1\"");
	CHECK(ini.get("Controls", "player_2_connected") == "false");
	CHECK(ini.get("Controls", "player_0_vibration_enabled") == "true");

	ctx.settings = Settings({}, { { "fritchii_rumble", "false" } }, {});
	Launch(ctx).prepare();
	ini = IniFile::load(tmp.path / "emulators" / "fritchii" / "fritchii" / "qt-config.ini");
	CHECK(ini.get("Controls", "player_0_vibration_enabled") == "false");
	CHECK(ini.get("Controls", "player_1_vibration_enabled") == "false");

	// hotkey on select: the shortcuts use Minus, Home stays unbound
	ctx.controllers[0].inputs["hotkey"] = ctx.controllers[0].inputs["select"];
	Launch(ctx).prepare();
	ini = IniFile::load(tmp.path / "emulators" / "fritchii" / "fritchii" / "qt-config.ini");
	CHECK(ini.get("UI", "Shortcuts\\Main%20Window\\Exit%20Eglantine\\Controller_KeySeq") == "Minus+Plus");
	CHECK(ini.get("Controls", "player_0_button_home") == "\"\"");
}

static void testMelonDS()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "melonDS", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "melonds", "nds", "/roms/nds/Mario.nds");
	ctx.settings = Settings({}, { { "melonds_renderer", "1" }, { "melonds_layout", "2" } }, {});

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.argv.size() >= 3 && cmd.argv[cmd.argv.size() - 2] == "-f");
	CHECK(cmd.argv.back() == "/roms/nds/Mario.nds");
	CHECK(cmd.env["XDG_CONFIG_HOME"] == (tmp.path / "emulators" / "melonds").string());

	fs::path file = tmp.path / "emulators" / "melonds" / "melonDS" / "melonDS.toml";
	IniFile toml = IniFile::load(file);
	CHECK(readFile(file).starts_with("MouseHide = false\n"));   // top-level keys first
	CHECK(toml.get("3D", "Renderer") == "1");
	CHECK(toml.get("Screen", "UseGL") == "true");
	CHECK(toml.get("Instance0.Window0", "ScreenLayout") == "2");
	CHECK(toml.get("Emu", "ExternalBIOSEnable") == "false");   // no BIOS: melonDS's own
	CHECK(toml.get("Instance0", "SaveFilePath") == "\"" + (tmp.path / "saves" / "nds").string() + "\"");

	// player 1's pad: buttons by number, hats as 0x100 | hat << 4 | direction
	CHECK(toml.get("Instance0.Joystick", "A") == "0");
	CHECK(toml.get("Instance0.Joystick", "Start") == "7");
	CHECK(toml.get("Instance0.Joystick", "Up") == "257");
	CHECK(toml.get("Instance0.Joystick", "Left") == "264");

	// with the three BIOS files, the real BIOS
	for (const char* bios : { "bios7.bin", "bios9.bin", "firmware.bin" })
		writeFile(tmp.path / "bios" / bios, "");
	Launch(ctx).prepare();
	CHECK(IniFile::load(file).get("Emu", "ExternalBIOSEnable") == "true");
}

static void testMupen64Plus()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "mupen64plus", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "mupen64plus", "n64", "/roms/n64/Mario.z64");
	ctx.core = "glide64mk2";
	ctx.controllers = { makePad(1, 0) };
	ctx.settings = Settings({ { "ratio", "16/9" } }, { { "mupen64plus.Core.R4300Emulator", "2" } }, {});

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.argv.back() == "/roms/n64/Mario.z64");
	CHECK(std::ranges::find(cmd.argv, "mupen64plus-video-glide64mk2") != cmd.argv.end());
	CHECK(std::ranges::find(cmd.argv, (tmp.path / "emulators" / "mupen64plus").string()) != cmd.argv.end());

	IniFile ini = IniFile::load(tmp.path / "emulators" / "mupen64plus" / "mupen64plus.cfg");
	CHECK(ini.get("Core", "Version") == "1.01");
	CHECK(ini.get("Core", "SaveStatePath") == (tmp.path / "saves" / "n64").string());
	CHECK(ini.get("Core", "R4300Emulator") == "2");
	CHECK(ini.get("Video-Glide64mk2", "aspect") == "1");
	CHECK(ini.get("Video-GLideN64", "AspectRatio") == "2");
	CHECK(ini.get("CoreEvents", "Joy Mapping Stop") == "");

	CHECK(ini.get("Input-SDL-Control1", "plugged") == "True");
	CHECK(ini.get("Input-SDL-Control1", "device") == "0");
	CHECK(ini.get("Input-SDL-Control1", "A Button") == "\"button(1)\"");   // ES b
	CHECK(ini.get("Input-SDL-Control1", "Z Trig") == "\"axis(2+)\"");      // ES l2
	CHECK(ini.get("Input-SDL-Control1", "DPad U") == "\"hat(0 Up)\"");
	CHECK(ini.get("Input-SDL-Control1", "X Axis") == "\"axis(0-,0+)\"");
	CHECK(ini.get("Input-SDL-Control1", "AnalogPeak") == "32768,32768");
	CHECK(ini.get("Input-SDL-Control1", "AnalogDeadzone") == "328,328");
	CHECK(ini.get("Input-SDL-Control2", "plugged") == "False");

	// the N64 layout, chosen in the options
	ctx.settings = Settings({ { "mupen64-controller1", "n64" } }, {}, {});
	Launch(ctx).prepare();
	ini = IniFile::load(tmp.path / "emulators" / "mupen64plus" / "mupen64plus.cfg");
	CHECK(ini.get("Input-SDL-Control1", "B Button") == "\"button(0)\"");    // ES a
	CHECK(ini.get("Input-SDL-Control1", "Z Trig") == "\"button(6)\"");      // ES select
	CHECK(ini.get("Input-SDL-Control1", "C Button D") == "\"axis(2+)\"");   // ES l2

	// without a video plugin, Mupen64Plus's default one
	ctx.core.clear();
	cmd = Launch(ctx).prepare();
	CHECK(std::ranges::find(cmd.argv, "--gfx") == cmd.argv.end());
}

static void testYmir()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "ymir", "#!/bin/sh\n", true);
	fs::path file = tmp.path / "emulators" / "ymir" / "Ymir.toml";
	writeFile(file, "ConfigVersion = 4\n\n[Input.Port2]\nPeripheralType = \"AnalogPad\"\n\n[Input.Port2.AnalogPad.Binds]\nA = [ \"old\" ]\n");

	LaunchContext ctx = makeContext(tmp.path, "ymir", "saturn", "/roms/saturn/Nights.chd");
	ctx.controllers = { makePad(1, 2) };
	ctx.settings = Settings({}, { { "ymir_aspect", "1.7777" } }, {});

	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.argv.back() == "/roms/saturn/Nights.chd");
	CHECK(std::ranges::find(cmd.argv, (tmp.path / "emulators" / "ymir").string()) != cmd.argv.end());

	IniFile toml = IniFile::load(file);
	CHECK(readFile(file).starts_with("ConfigVersion = 6\n"));
	CHECK(toml.get("Video", "ForcedAspect") == "\"16:9\"");
	CHECK(toml.get("General.PathOverrides", "SaveStates") == "\"" + (tmp.path / "saves" / "saturn" / "ymir").string() + "\"");
	CHECK(toml.get("Input.Port1", "PeripheralType") == "\"ControlPad\"");
	CHECK(toml.get("Input.Port1.ControlPad.Binds", "A") == "[ \"J\", \"GamepadX@2\" ]");
	CHECK(toml.get("Input.Port1.ControlPad.Binds", "DPad") == "[ \"GamepadLeftStick@2\", \"GamepadDPad@2\" ]");
	CHECK(toml.get("Input.Port1.ArcadeRacer", "Sensitivity") == "0.5");
	// player 2 is gone: its port is empty, the old bindings removed
	CHECK(toml.get("Input.Port2", "PeripheralType") == "\"None\"");
	CHECK(!toml.hasSection("Input.Port2.AnalogPad.Binds"));
}

static void testSupermodel()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "supermodel", "#!/bin/sh\n", true);
	// the install's Games.xml and stock ini, next to the program
	writeFile(tmp.path / "bin" / "Config" / "Games.xml", "<games/>\n");
	writeFile(tmp.path / "bin" / "Config" / "Supermodel.ini", "[ Global ]\nFullScreen = 0\n\n[ vf3 ]\nInputSystem = sdl\n");

	LaunchContext ctx = makeContext(tmp.path, "supermodel", "model3", "/roms/model3/vf3.zip");
	ctx.controllers = { makePad(1, 2), makePad(2, 0) };
	ctx.settings = Settings({}, { { "m3_wideScreen", "1" }, { "m3_vsync", "0" }, { "ppcFreq", "100" } }, {});
	ctx.screenWidth = 1920;
	ctx.screenHeight = 1080;
	ctx.architecture = Architecture::X86_64;

	Command cmd = Launch(ctx).prepare();
	fs::path home = tmp.path / "emulators" / "supermodel";
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.workingDirectory == home);
	CHECK(cmd.argv.back() == "/roms/model3/vf3.zip");
	auto has = [&cmd](const std::string& arg)
	{ return std::ranges::find(cmd.argv, arg) != cmd.argv.end(); };
	CHECK(has("-wide-screen"));
	CHECK(has("-no-vsync"));
	CHECK(has("-ppc-frequency=100"));
	CHECK(has("-res=1920,1080"));
	CHECK(has("-no-force-feedback"));
	CHECK(!has("-render-scale=1"));

	CHECK(fs::exists(home / "Config" / "Games.xml"));
	CHECK(fs::is_symlink(home / "NVRAM"));
	CHECK(fs::is_directory(tmp.path / "saves" / "model3" / "NVRAM"));

	IniFile ini = IniFile::load(home / "Config" / "Supermodel.ini");
	CHECK(ini.get("Global", "FullScreen") == "0");
	CHECK(ini.get("Global", "InputSystem") == "sdlgamepad");
	CHECK(ini.get("vf3", "InputSystem") == "sdlgamepad");
	CHECK(ini.get("Global", "InputStart1") == "KEY_1,JOY3_BUTTON8");
	CHECK(ini.get("Global", "InputPunch") == "KEY_A,JOY3_BUTTON3");
	CHECK(ini.get("Global", "InputAccelerator") == "KEY_UP,JOY3_RZAXIS_POS");
	CHECK(ini.get("Global", "InputSteering") == "JOY3_XAXIS");
	CHECK(ini.get("Global", "InputCoin2") == "KEY_4,JOY1_BUTTON7");
	CHECK(ini.get("Global", "NVRAMPath") == (tmp.path / "saves" / "model3" / "NVRAM").string());
	CHECK(ini.get("Global", "Outputs") == "none");

	// ARM boards render at scale 1 unless told otherwise
	ctx.architecture = Architecture::AArch64;
	auto args = Launch(ctx).prepare().argv;
	CHECK(std::ranges::find(args, "-render-scale=1") != args.end());
}

static void testStella()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "stella", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "stella", "atari2600", "/roms/atari2600/Pitfall.a26");
	ctx.controllers = { makePad(1, 0) };
	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.closeOnHotkey == true);
	CHECK(cmd.argv.size() == 4);
	CHECK(cmd.argv[1] == "-fullscreen");
	CHECK(cmd.argv.back() == "/roms/atari2600/Pitfall.a26");
	CHECK(cmd.env.contains("SDL_GAMECONTROLLERCONFIG"));

	ctx.settings = Settings({}, {
	                                { "stella_video", "opengl" },
	                                { "stella_vsync", "false" },
	                                { "stella_tv_filter", "2" },
	                                { "stella_scanlines", "25" },
	                                { "stella_interpolation", "true" },
	                                { "stella_aspect", "false" },
	                                { "stella_stereo", "true" },
	                                { "stella_volume", "50" },
	                            },
	    {});
	cmd = Launch(ctx).prepare();
	auto option = [&cmd](const std::string& name)
	{
		auto it = std::ranges::find(cmd.argv, name);
		return it != cmd.argv.end() && std::next(it) != cmd.argv.end() ? *std::next(it) : std::string();
	};
	CHECK(option("-video") == "opengl");
	CHECK(option("-vsync") == "0");
	CHECK(option("-tv.filter") == "2");
	CHECK(option("-tv.scanlines") == "25");
	CHECK(option("-tia.inter") == "1");
	CHECK(option("-tia.correct_aspect") == "0");
	CHECK(option("-audio.stereo") == "1");
	CHECK(option("-audio.volume") == "50");
}

static void testDosboxStaging()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "dosbox-staging", "#!/bin/sh\n", true);
	fs::path game = tmp.path / "roms" / "dos" / "Doom.pc";
	writeFile(game / "DOSBOX.BAT", "doom.exe\n");
	writeFile(game / "dosbox.conf", "[cpu]\n");
	writeFile(tmp.path / "emulators" / "dosbox" / "dosbox-staging.conf", "");

	LaunchContext ctx = makeContext(tmp.path, "dosbox_staging", "dos", game);
	Command cmd = Launch(ctx).prepare();
	auto has = [&cmd](const std::string& arg)
	{ return std::ranges::find(cmd.argv, arg) != cmd.argv.end(); };
	CHECK(cmd.workingDirectory == game);
	CHECK(has("--fullscreen"));
	CHECK(has("set GAMECONF=dosbox.conf"));
	CHECK(has("DOSBOX.BAT"));
	CHECK(has("set RESCONF=" + (tmp.path / "emulators" / "dosbox" / "dosbox-staging.conf").string()));
	CHECK(cmd.argv.back() == "--exit");

	// a folder without them: a C:\> prompt
	fs::path bare = tmp.path / "roms" / "dos" / "Keen.pc";
	fs::create_directories(bare);
	ctx.game.rom = bare;
	CHECK(Launch(ctx).prepare().argv.back() == "c:");
}

static void testScummVM()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "scummvm", "#!/bin/sh\n", true);
	fs::path rom = tmp.path / "roms" / "scummvm" / "Monkey Island" / "monkey.scummvm";
	writeFile(rom, "");

	LaunchContext ctx = makeContext(tmp.path, "scummvm", "scummvm", rom);
	ctx.controllers = { makePad(1, 2) };
	ctx.settings = Settings({}, {
	                                { "scumm_stretch", "pixel-perfect" },
	                                { "scumm_subtitles", "true" },
	                                { "scumm_music_volume", "64" },
	                                { "scumm_sfx_volume", "128" },
	                                { "scumm_speech_volume", "255" },
	                            },
	    {});
	Command cmd = Launch(ctx).prepare();
	auto has = [&cmd](const std::string& arg)
	{ return std::ranges::find(cmd.argv, arg) != cmd.argv.end(); };
	CHECK(cmd.argv.back() == "monkey");
	CHECK(has("--joystick=2"));
	CHECK(has("--stretch-mode=pixel-perfect"));
	CHECK(has("--subtitles"));
	CHECK(has("--music-volume=64"));
	CHECK(has("--sfx-volume=128"));
	CHECK(has("--speech-volume=255"));
	CHECK(has("--path=" + rom.parent_path().string()));
	CHECK(has("--savepath=" + (tmp.path / "saves" / "scummvm").string()));
	CHECK(IniFile::load(tmp.path / "emulators" / "scummvm" / "scummvm.ini").get("scummvm", "gui_browser_native") == "false");

	// a game id written in the file, then one ScummVM cannot take
	writeFile(rom, "  SCUMM:Monkey\n");
	CHECK(Launch(ctx).prepare().argv.back() == "scumm:monkey");
	writeFile(rom, "not a game id");
	CHECK(Launch(ctx).prepare().argv.back() == "--auto-detect");
}

static void testVita3K()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "Vita3K", "#!/bin/sh\n", true);
	fs::path config = tmp.path / "emulators" / "vita3k" / "config.yml";
	writeFile(config, "---\nlle-modules:\n  - libfoo\nbackend-renderer: Vulkan\n...\n");

	LaunchContext ctx = makeContext(tmp.path, "vita3k", "psvita", "/roms/psvita/Persona 4 Golden [PCSG00004].zip");
	ctx.settings = Settings({}, { { "vita3k_resolution", ".5" }, { "vita3k_vsync", "0" } }, {});
	Command cmd = Launch(ctx).prepare();
	// not installed yet: Vita3K installs the file
	CHECK(cmd.argv.back() == "/roms/psvita/Persona 4 Golden [PCSG00004].zip");
	CHECK(contains(cmd.argv, "-c"));

	YamlFile yaml = YamlFile::load(config);
	CHECK(yaml.get({ "pref-path" }) == (tmp.path / "saves" / "psvita").string());
	CHECK(yaml.get({ "resolution-multiplier" }) == "0.5");
	CHECK(yaml.get({ "v-sync" }) == "false");
	CHECK(yaml.get({ "backend-renderer" }) == "Vulkan");   // the player's choice is kept
	CHECK(yaml.toString().find("  - libfoo") != std::string::npos);

	// installed: started by its title id
	fs::create_directories(tmp.path / "saves" / "psvita" / "ux0" / "app" / "PCSG00004");
	cmd = Launch(ctx).prepare();
	CHECK(cmd.argv[cmd.argv.size() - 2] == "-r");
	CHECK(cmd.argv.back() == "PCSG00004");
}

static void testShadPS4()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "shadps4", "#!/bin/sh\n", true);
	fs::path game = tmp.path / "roms" / "ps4" / "Bloodborne";
	writeFile(game / "eboot.bin", "");
	fs::path config = tmp.path / "emulators" / "shadps4" / "shadPS4" / "config.json";
	writeFile(config, R"({"General": {"volume_slider": 80}, "Keys": "kept"})");

	LaunchContext ctx = makeContext(tmp.path, "shadps4", "ps4", game);
	ctx.settings = Settings({}, { { "shadps4_present_mode", "Fifo" }, { "shadps4_neo_mode", "1" } }, {});
	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.argv[1] == "--game");
	CHECK(cmd.argv[2] == (game / "eboot.bin").string());
	CHECK(cmd.env["XDG_DATA_HOME"] == (tmp.path / "emulators" / "shadps4").string());
	CHECK(fs::is_directory(tmp.path / "emulators" / "shadps4" / "shadPS4" / "input_config"));

	std::string json = readFile(config);
	CHECK(json.find("\"volume_slider\": 80") != std::string::npos);
	CHECK(json.find("\"Keys\": \"kept\"") != std::string::npos);
	CHECK(json.find("\"present_mode\": \"Fifo\"") != std::string::npos);
	CHECK(json.find("\"neo_mode\": true") != std::string::npos);
	CHECK(json.find("\"path\": \"" + (tmp.path / "roms" / "ps4").string() + "\"") != std::string::npos);

	// a file inside the game folder, a .zar
	ctx.game.rom = game / "Bloodborne.ps4";
	CHECK(Launch(ctx).prepare().argv[2] == (game / "eboot.bin").string());
	ctx.game.rom = tmp.path / "roms" / "ps4" / "Game.ZAR";
	writeFile(ctx.game.rom, "");
	CHECK(Launch(ctx).prepare().argv[2] == ctx.game.rom.string());

	ctx.architecture = Architecture::AArch64;
	CHECK(refused(ctx));
}

static void testRedream()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "redream", "#!/bin/sh\n", true);
	fs::path home = tmp.path / "emulators" / "redream";
	writeFile(home / "redream.cfg", "volume=50\nres=1\nport0=dev:9,desc:old,type:controller\n");

	LaunchContext ctx = makeContext(tmp.path, "redream", "dreamcast", "/roms/dreamcast/Crazy Taxi.chd");
	ctx.controllers = { makePad(1, 0), makePad(2, 1) };
	ctx.settings = Settings({}, { { "redreamRender", "hle_perpixel" } }, {});
	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.argv[0] == (home / "redream").string());
	CHECK(fs::exists(home / "redream"));
	CHECK(cmd.argv[1] == "/roms/dreamcast/Crazy Taxi.chd");

	std::string cfg = readFile(home / "redream.cfg");
	CHECK(cfg.find("volume=50\n") != std::string::npos);   // the player's line
	CHECK(cfg.find("res=1") == std::string::npos);         // ES's setting replaces it
	CHECK(cfg.find("res=2\n") != std::string::npos);
	CHECK(cfg.find("desc:old") == std::string::npos);
	CHECK(cfg.find("port1=dev:5,desc:030000005e0400008e02000010010000,type:controller\n") != std::string::npos);
	CHECK(cfg.find("renderer=gl_hle_perpixel\n") != std::string::npos);
	// one profile for the two pads of the same model
	CHECK(cfg.find("profile0=") != std::string::npos);
	CHECK(cfg.find("profile1=") == std::string::npos);

	std::string profile = cfg.substr(cfg.find("profile0="));
	profile.resize(profile.find('\n'));
	CHECK(profile.find(",b:joy0,") != std::string::npos);   // ES "a" is the Dreamcast B
	CHECK(profile.find(",rtrig:+axis5,") != std::string::npos);
	CHECK(profile.find(",dpad_left:hat2,") != std::string::npos);
	CHECK(profile.find(",ljoy_up:-axis1,") != std::string::npos);
	CHECK(profile.ends_with(",exit:f10"));
}

static void testFlycastMatch()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "flycast", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "flycast", "naomi", "/roms/naomi/mvsc2.zip");
	ctx.settings = Settings({}, { { "flycast_resolution", "2x" } }, {});
	Netplay game;
	game.mode = Netplay::Mode::Client;
	game.host = "127.0.0.1";
	game.port = 40123;
	ctx.netplay = game;
	const fs::path saves = ctx.paths.cache / "versus" / "saves";
	writeFile(saves / "flycast" / "mvsc2.zip.nvmem", "the last match");
	const Command cmd = Launch(ctx).prepare();
	for (const char* option : { "network:GGPO=yes", "network:GGPODelay=0", "network:ActAsServer=no", "network:server=127.0.0.1:40123",
	         "network:EnableUPnP=no", "config:LuaFileName=es-versus.lua", "config:rend.Resolution=960" })
		CHECK(contains(cmd.argv, option));
	CHECK(cmd.argv.back() == "/roms/naomi/mvsc2.zip");
	CHECK(cmd.env.at("XDG_DATA_HOME") == saves.string());
	CHECK(cmd.env.at("ES_VERSUS_FOLDER") == saves.parent_path().string());
	CHECK(fs::is_directory(saves) && !fs::exists(saves / "flycast" / "mvsc2.zip.nvmem"));   // both players start with the same saves
	CHECK(fs::exists(fs::path(cmd.env.at("XDG_CONFIG_HOME")) / "flycast" / "es-versus.lua"));

	ctx.netplay->mode = Netplay::Mode::Host;
	CHECK(contains(Launch(ctx).prepare().argv, "network:ActAsServer=yes"));
	ctx.netplay.reset();
	CHECK(!contains(Launch(ctx).prepare().argv, "network:GGPO=yes"));
}

static void testFlycast()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "flycast", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "flycast", "naomi", "/roms/naomi/mvsc2.zip");
	ctx.controllers = { makePad(1, 1), makePad(2, 0) };
	ctx.settings = Settings({}, { { "flycast_resolution", "2x" } }, {});
	const Command cmd = Launch(ctx).prepare();
	CHECK(contains(cmd.argv, "window:fullscreen=yes"));
	CHECK(contains(cmd.argv, "config:rend.Resolution=960"));
	CHECK(contains(cmd.argv, "input:maple_sdl_joystick_1=0"));   // the first player has the second pad
	CHECK(contains(cmd.argv, "input:maple_sdl_joystick_0=1"));
	CHECK(contains(cmd.argv, "input:device2=0"));
	CHECK(cmd.argv.back() == "/roms/naomi/mvsc2.zip");
	CHECK(cmd.env.at("XDG_DATA_HOME").ends_with("/dreamcast"));
	CHECK(fs::is_directory(cmd.env.at("XDG_DATA_HOME")));
	CHECK(fs::is_directory(cmd.env.at("XDG_CONFIG_HOME")));
	CHECK(cmd.closeOnHotkey);
}

static void testHatari()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "hatari", "#!/bin/sh\n", true);
	fs::path config = tmp.path / "emulators" / "hatari" / "hatari.cfg";
	writeFile(config, "[Joystick3]\nnJoyId = 2\nnJoystickMode = 1\n");

	LaunchContext ctx = makeContext(tmp.path, "hatari", "atarist", "/roms/atarist/Dungeon Master.st");
	ctx.settings = Settings({}, {
	                                { "model", "1040ste_auto" },
	                                { "language", "fr" },
	                                { "hatari_cpu_clock", "32" },
	                                { "hatari_frameskip", "2" },
	                                { "hatari_monitor", "mono" },
	                                { "hatari_sound", "44100" },
	                                { "hatari_fast_forward", "true" },
	                                { "hatari_statusbar", "true" },
	                            },
	    {});
	CHECK(refused(ctx));   // no TOS

	writeFile(tmp.path / "bios" / "tos162us.img", "");
	writeFile(tmp.path / "bios" / "tos106fr.img", "");
	Command cmd = Launch(ctx).prepare();
	CHECK(contains(cmd.argv, "ste"));
	// EmuTOS, then 1.62, then 1.06: the best version before the language
	CHECK(contains(cmd.argv, (tmp.path / "bios" / "tos162us.img").string()));
	CHECK(cmd.argv[cmd.argv.size() - 4] == "--disk-a");
	auto option = [&cmd](const std::string& name)
	{
		auto it = std::ranges::find(cmd.argv, name);
		return it != cmd.argv.end() && std::next(it) != cmd.argv.end() ? *std::next(it) : std::string();
	};
	CHECK(option("--cpuclock") == "32");
	CHECK(option("--frameskips") == "2");
	CHECK(option("--monitor") == "mono");
	CHECK(option("--sound") == "44100");
	CHECK(option("--fast-forward") == "true");

	IniFile ini = IniFile::load(config);
	CHECK(ini.get("Screen", "bShowStatusbar") == "TRUE");
	CHECK(ini.get("Joystick3", "nJoyId") == "-1");
	CHECK(ini.get("Joystick1", "nJoyId") == "0");
	CHECK(ini.get("Joystick1", "nJoyBut1Index") == "3");   // ES "y"
	CHECK(ini.get("Log", "bConfirmQuit") == "FALSE");

	ctx.game.rom = "/roms/atarist/Disk.hd";
	ctx.settings = Settings({}, { { "hatari_drive", "ACSI" } }, {});
	writeFile(tmp.path / "bios" / "tos104uk.img", "");
	cmd = Launch(ctx).prepare();
	CHECK(cmd.argv[cmd.argv.size() - 2] == "--acsi");
}

static void testVice()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "x64sc", "#!/bin/sh\n", true);
	writeFile(tmp.path / "bin" / "xvic", "#!/bin/sh\n", true);
	fs::path vicerc = tmp.path / "emulators" / "vice" / "vicerc";
	writeFile(vicerc, "[C64SC]\nSidModel=1\n");

	LaunchContext ctx = makeContext(tmp.path, "vice", "c64", "/roms/c64/Elite.d64");
	ctx.controllers = { makePad(1, 3), makePad(2, 1) };
	ctx.settings = Settings({}, {
	                                { "noborder", "1" },
	                                { "vice.C64SC.DriveSoundEmulation", "1" },
	                                { "vice_drive_type", "1581" },
	                                { "vice_true_drive", "true" },
	                                { "vice_video_filter", "2" },
	                            },
	    {});
	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.argv[0] == (tmp.path / "bin" / "x64sc").string());
	CHECK(cmd.argv[1] == "-config");
	CHECK(cmd.argv.back() == "/roms/c64/Elite.d64");

	std::string rc = readFile(vicerc);
	CHECK(rc.find("SidModel=1\n") != std::string::npos);
	CHECK(rc.find("VICIIFullscreen=1\n") != std::string::npos);
	CHECK(rc.find("VICIIBorderMode=3\n") != std::string::npos);
	CHECK(rc.find("JoyDevice2=7\n") != std::string::npos);   // player 1, the fourth pad
	CHECK(rc.find("JoyDevice1=5\n") != std::string::npos);
	CHECK(rc.find("DriveSoundEmulation=1\n") != std::string::npos);
	CHECK(rc.find("SidModel=1\n") != std::string::npos);   // the player's resource is kept
	CHECK(rc.find("Drive8Type=1581\n") != std::string::npos);
	CHECK(rc.find("Drive8TrueEmulation=1\n") != std::string::npos);
	CHECK(rc.find("VICIIFilter=2\n") != std::string::npos);

	std::string map = readFile(tmp.path / "emulators" / "vice" / "joymap.vjm");
	CHECK(map.find("\n3 1 1 1 16\n") != std::string::npos);   // ES "b" is fire
	CHECK(map.find("\n3 2 0 1 1\n") != std::string::npos);    // hat up
	CHECK(map.find("\n3 1 6 4\n") != std::string::npos);      // select opens the menu

	// swapping the two joystick ports
	ctx.settings = Settings({}, { { "vice_swap_joysticks", "true" }, { "vice_sid_model", "0" } }, {});
	Launch(ctx).prepare();
	rc = readFile(vicerc);
	CHECK(rc.find("SidModel=0\n") != std::string::npos);
	CHECK(rc.find("JoyDevice1=7\n") != std::string::npos);
	CHECK(rc.find("JoyDevice2=5\n") != std::string::npos);

	// the VIC-20: its own program, port 1 only
	ctx.game.system = "c20";
	ctx.game.rom = "/roms/c20/Gorf.prg";
	cmd = Launch(ctx).prepare();
	CHECK(cmd.argv[0] == (tmp.path / "bin" / "xvic").string());
	CHECK(IniFile::load(vicerc).get("VIC20", "JoyDevice1") == "7");
	CHECK(!IniFile::load(vicerc).get("VIC20", "JoyDevice2"));

	ctx.core = "x128";
	writeFile(tmp.path / "bin" / "x128", "#!/bin/sh\n", true);
	CHECK(Launch(ctx).prepare().argv[0] == (tmp.path / "bin" / "x128").string());

	// the Flatpak runs the machine as one of its commands
	ctx.core.clear();
	ctx.installedEmulators["vice"] = { "flatpak", "run", "net.sf.VICE" };
	writeFile(tmp.path / "bin" / "flatpak", "#!/bin/sh\n", true);
	cmd = Launch(ctx).prepare();
	// before the application id, with the --env= options
	auto app = std::ranges::find(cmd.argv, "net.sf.VICE");
	auto command = std::ranges::find(cmd.argv, "--command=xvic");
	CHECK(command < app && app != cmd.argv.end());
}

static void testOpenMSX()
{
	TempDir tmp;
	PathOverride path(tmp.path / "bin");
	writeFile(tmp.path / "bin" / "openmsx", "#!/bin/sh\n", true);

	LaunchContext ctx = makeContext(tmp.path, "openmsx", "msx2", "/roms/msx2/Aleste.rom");
	Command cmd = Launch(ctx).prepare();
	CHECK(cmd.argv[1] == "-machine");
	CHECK(cmd.argv[2] == "Boosted_MSX2_EN");
	CHECK(cmd.argv[3] == "-cart");
	CHECK(cmd.env["OPENMSX_HOME"] == (tmp.path / "emulators" / "openmsx").string());

	std::string script = readFile(tmp.path / "emulators" / "openmsx" / "es-launch.tcl");
	CHECK(script.find("plug joyporta joystick1\n") != std::string::npos);
	CHECK(script.find("bind \"joy1 button3 down\" \"keymatrixdown 6 0x40\"\n") != std::string::npos);
	CHECK(script.find("set fullspeedwhenloading on\n") != std::string::npos);

	ctx.settings = Settings({}, {
	                                { "openmsx_machine", "Boosted_MSXturboR_with_IDE" },
	                                { "openmsx_scale", "3" },
	                                { "openmsx_scanlines", "50" },
	                                { "openmsx_fullscreen", "true" },
	                            },
	    {});
	cmd = Launch(ctx).prepare();
	CHECK(contains(cmd.argv, "Boosted_MSXturboR_with_IDE"));
	script = readFile(tmp.path / "emulators" / "openmsx" / "es-launch.tcl");
	CHECK(script.find("set scale_factor 3\n") != std::string::npos);
	CHECK(script.find("set scanline 50\n") != std::string::npos);
	CHECK(script.find("set fullscreen on\n") != std::string::npos);

	// a disk as the hard disk, a cassette, a laserdisc in a zip, two disks
	ctx.settings = Settings({}, { { "openmsx_disk", "hda" } }, {});
	ctx.game.rom = "/roms/msx2/Game.DSK";
	CHECK(Launch(ctx).prepare().argv[3] == "-hda");
	ctx.game.rom = "/roms/msx2/Game.cas";
	CHECK(Launch(ctx).prepare().argv[3] == "-cassetteplayer");

	// a zip written by hand: one stored file, "Astron Belt.ogv"
	std::string name = "Astron Belt.ogv";
	auto u16 = [](uint16_t v)
	{ return std::string{ char(v & 0xff), char(v >> 8) }; };
	auto u32 = [&](uint32_t v)
	{ return u16(uint16_t(v & 0xffff)) + u16(uint16_t(v >> 16)); };
	std::string local = std::string("PK\x03\x04", 4) + std::string(22, '\0') + u16(uint16_t(name.size())) + u16(0) + name;
	std::string central = std::string("PK\x01\x02", 4) + std::string(24, '\0') + u16(uint16_t(name.size())) + u16(0) + u16(0) + std::string(12, '\0') + name;
	std::string end = std::string("PK\x05\x06", 4) + std::string(4, '\0') + u16(1) + u16(1) + u32(uint32_t(central.size())) + u32(uint32_t(local.size())) + u16(0);
	fs::path zip = tmp.path / "roms" / "Astron.zip";
	writeFile(zip, local + central + end);
	ctx.game.rom = zip;
	auto args = Launch(ctx).prepare().argv;
	CHECK(args[2] == "Pioneer_PX-7");
	CHECK(args[3] == "-laserdisc");

	fs::path list = tmp.path / "roms" / "Game.openmsx";
	writeFile(list, "Disk1.dsk\nDisk2.dsk\n");
	ctx.game.rom = list;
	args = Launch(ctx).prepare().argv;
	CHECK(args[3] == "-diska");
	CHECK(args[6] == (tmp.path / "roms" / "Disk2.dsk").string());
}

void tests::runStandaloneTests()
{
	testWriteFile();
	testXemuEepromOnFullDisk();
	testIniFile();
	testGamepad();
	testRegistry();
	testDuckStation();
	testPcsx2();
	testPpsspp();
	testDolphin();
	testXemu();
	testXemuDiskOnFullDisk();
	testXbased();
	testXenia();
	testAzahar();
	testCemu();
	testYamlFile();
	testCommandBefore();
	testRpcs3();
	testEden();
	testFritchii();
	testMelonDS();
	testMupen64Plus();
	testYmir();
	testSupermodel();
	testStella();
	testDosboxStaging();
	testScummVM();
	testVita3K();
	testShadPS4();
	testRedream();
	testFlycast();
	testFlycastMatch();
	testHatari();
	testVice();
	testOpenMSX();
}
