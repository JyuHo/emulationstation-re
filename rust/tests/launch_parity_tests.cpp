// Compares the launch of made-up games in Rust with the C++ generators it replaced (reference/): the command, its
// environment and the files that are written. Built with -DES_TESTS=ON, run with ctest.

#include "es-launcher/LaunchError.h"
#include "es-launcher/Launcher.h"
#include "reference/AzaharGenerator.h"
#include "reference/CemuGenerator.h"
#include "reference/DolphinGenerator.h"
#include "reference/DosboxStagingGenerator.h"
#include "reference/DuckStationGenerator.h"
#include "reference/EdenGenerator.h"
#include "reference/FritchiiGenerator.h"
#include "reference/HatariGenerator.h"
#include "reference/MelonDSGenerator.h"
#include "reference/Mupen64PlusGenerator.h"
#include "reference/OpenMSXGenerator.h"
#include "reference/Pcsx2Generator.h"
#include "reference/PpssppGenerator.h"
#include "reference/RedreamGenerator.h"
#include "reference/RetroArchGenerator.h"
#include "reference/Rpcs3Generator.h"
#include "reference/ScummVMGenerator.h"
#include "reference/ShadPS4Generator.h"
#include "reference/StellaGenerator.h"
#include "reference/SupermodelGenerator.h"
#include "reference/ViceGenerator.h"
#include "reference/Vita3KGenerator.h"
#include "reference/XemuGenerator.h"
#include "reference/XeniaGenerator.h"
#include "reference/YmirGenerator.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace
{
	namespace fs = std::filesystem;
	using namespace es::launcher;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& what)
	{
		if (!condition && ++failures <= 10)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for:\n%s\n", __FILE__, line, expression, what.c_str());
	}

#define CHECK(x, what) check((x), #x, __LINE__, (what))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	bool oneIn(int count)
	{
		return generator() % static_cast<unsigned>(count) == 0;
	}

	std::string pick(std::initializer_list<const char*> texts)
	{
		return texts.begin()[generator() % texts.size()];
	}

	fs::path root;

	void write(const fs::path& file, const std::string& text, bool isProgram = false)
	{
		fs::create_directories(file.parent_path());
		std::ofstream(file) << text;
		if (isProgram)
			fs::permissions(file, fs::perms::owner_all);
	}

	std::string read(const fs::path& file)
	{
		std::ifstream in(file);
		return std::string(std::istreambuf_iterator<char>(in), {});
	}

	// The options of the emulators: the ones that their code asks for
	std::vector<std::string> options;

	void readOptions(const std::string& emulator, std::initializer_list<const char*> names)
	{
		for (const char* name : names)
			options.push_back(emulator + name);
	}

	const std::vector<std::string> cores = { "atari800", "beetle-saturn", "bluemsx", "bsnes", "bsnes_hd", "bsnes_hd_beta", "desmume", "dosbox_pure", "fbneo", "fceumm", "flycast", "gambatte", "genesis_plus_gx", "genesis_plus_gx_expanded", "genesisplusgx", "genesisplusgx-expanded", "handy", "hatarib", "kronos", "mame078plus", "mame2003_plus", "mednafen_pce", "mednafen_pce_fast", "mednafen_psx", "mednafen_psx_hw", "mednafen_saturn", "mednafen_supergrafx", "mednafen_vb", "mednafen_wswan", "melonds", "melondsds", "mesen", "mgba", "mupen64plus-next", "mupen64plus_next", "neocd", "nestopia", "opera", "parallel_n64", "pce", "pce_fast", "pcsx_rearmed", "picodrive", "pokemini", "ppsspp", "puae", "scummvm", "snes9x", "stella", "swanstation", "vb", "vba-m", "vbam", "vice_x128", "vice_x64", "vice_x64sc", "vice_xpet", "vice_xplus4", "vice_xscpu64", "vice_xvic", "virtualjaguar", "yabasanshiro" };

	bool isRetroArch(const std::string& emulator)
	{
		return emulator == "libretro" || emulator == "retroarch";
	}

	Settings::Layer randomOptions()
	{
		Settings::Layer layer;
		for (const std::string& key : options)
			if (oneIn(4))
				layer[key] = pick({ "enabled", "disabled", "ACSI", "SCSI", "port1", "port2", "port12", "both", "h", "v", "nintendo-vc", "weird colors", "5", "261", "517", "exact", "C64SX PAL", "GB - Disabled", "GB - SmartColor", "GBC - Game Specific", "custom", "Special 2", "AES Asia", "AES Japan", "MVS USA", "16:9 adjusted", "widescreen", "auto_rumble", "enabled_with_speedhack", "fightstick", "gl", "glcore", "megadrive", "Hybrid Top-Ratio3", "Hybrid Bottom", "Top-Ratio2", "http://host/a?b=c", "8/7", "core", "auto", "", "1", "0", "true", "off", "yes", "OpenGL", "50", "+5", "-3", ".5", "2.0", "a \"b\" \\c: #", "null", "fr", "1.5x", "16/9", "4/3", "n64", "High", "Low", "automatic", "1040ste_162", "falcon_auto", "ACSI", "hda", "50hz", "uncapped", "vk_x", "4-ssaa", "preload", "1-true", "x-normal", "1.7777", "false", "vulkan", "AnalogController", "NeGcon", "PlayStationMouse", "MissionStick", "8", "4", "10", "15", "net", "legacy", "host", "__manual__", "Auto (Match Window)", "cc", "pro", "side", "in", "smaller", "larger", "6a", "scanlines", "crt", "Sony", "Relaxed", "Disable", "Shader Recompiler", "PS3 Native", "OpenGL", "ja_JP", "ui", "2", "3", "1e3", "none", "Cerbios.bin", "../x", "\xff caf\xc3\xa9" });
		return layer;
	}

	Controller randomPad()
	{
		Controller pad;
		pad.player = static_cast<int>(generator() % 3);
		pad.deviceIndex = static_cast<int>(generator() % 4) - 1;
		pad.guid = pick({ "030000004C05A1B2E60C000011810000", "030000004c050000cc09000011810000", "050000004c0500006802000000000000", "030000005e0400008e02000010010000", "", "050000007e0500001920000001800000", "05000000c82d00005106000000010000", "030000AB7e0500000920000011810000" });
		pad.name = pick({ "Pad", "Pad, two", "N64 Controller", "caf\xc3\xa9 \xff", "8BitDo M30 gamepad", "8BitDo N64 Modkit" });
		pad.devicePath = pick({ "", "/dev/input/event\"3" });
		for (const char* name : { "a", "b", "x", "y", "select", "start", "hotkey", "l2", "r2", "l3", "r3", "pageup", "pagedown", "up", "down", "left", "right",
		         "joystick1up", "joystick1down", "joystick1left", "joystick1right", "joystick2up", "joystick2down", "joystick2left" })
			if (!oneIn(4))
				pad.inputs[name] = { static_cast<InputBinding::Type>(generator() % 4), static_cast<int>(generator() % 5), std::array{ -1, 0, 1, 2, 4, 8 }[generator() % 6] };
		return pad;
	}

	std::string number(size_t value, int bytes)
	{
		std::string text;
		for (; bytes > 0; --bytes, value >>= 8)
			text += static_cast<char>(value & 0xFF);
		return text;
	}

	// A zip archive with these files, that are empty
	std::string archive(const std::vector<std::string>& names)
	{
		std::string files;
		std::string directory;
		for (const std::string& name : names)
		{
			const std::string end = number(name.size(), 2) + number(0, 2);
			directory += std::string("PK\1\2") + std::string(24, '\0') + end + std::string(10, '\0') + number(files.size(), 4) + name;
			files += std::string("PK\3\4") + std::string(22, '\0') + end + name;
		}
		return files + directory + "PK\5\6" + std::string(4, '\0') + number(names.size(), 2) + number(names.size(), 2) + number(directory.size(), 4) + number(files.size(), 4) + number(0, 2);
	}

	// The folder of a game, with some of the files that the emulators look for. Gives the path of the game.
	fs::path randomGame()
	{
		const fs::path folder = root / "roms" / pick({ "Doom.pc", "Monkey Island", "\xff bad", "a.b", "Game [PCSG00004]" });
		fs::remove_all(folder);
		fs::create_directories(folder);
		for (const char* name : { "dosbox.cfg", "DOSBOX.CONF", "Dosbox.bat", "other.txt", "eboot.bin" })
			if (oneIn(3))
				write(folder / name, "x");
		if (oneIn(2))
			write(folder / "PS3_GAME" / "USRDIR" / "EBOOT.BIN", "x");
		if (oneIn(3))
			write(folder / pick({ "code", "a/code", "content" }) / "U-King.rpx", "x");
		if (oneIn(8))
			fs::create_directories(folder / "dosbox.conf");   // not a file

		const fs::path game = folder / pick({ "monkey.scummvm", "Monkey.scummvm", "a.b.scummvm", ".scummvm", "game.a26", "Game.ZAR", ".zar", "Persona [PCSG00004].zip", "x [b] [PCSG00004].vpk", "eboot.bin", "Disk.HD", "Disk.gemdos", "Game.dsk", "Tape.cas", "Games.zip", "Two.openmsx", "Halo.xbox360", "Mario.z64", "Discs.m3u", "vf3.zip", "Demon.iso", "Flower.psn", "Myst (Disc 1).chd", "Doom.dos" });
		if (!oneIn(6))
			write(game, pick({ "", "  SCUMM:Monkey\r\n", "monkey", "not a game", "a:b:c", "\v\f x \t", "\xff", "one\ntwo", " //eboot.bin \r\nx", "a.dsk\r\n\n b.dsk\nc", "a.rom\nb.rom", "short\n npub 30001 \r\n", "#x\n/bin/sh \r\n//none/a.cue\n\nb c.cue", "a.rom" }));
		if (game.extension() == ".zip" && !oneIn(4))
			write(game, archive({ pick({ "read.me", "x/", "a.dsk/" }), pick({ "Game.CAS", "b.dsk", "c.rom", ".ogv" }), "last.ogv" }));

		switch (generator() % 6)
		{
		case 0:
			return folder;
		case 1:
			return folder / "";
		case 2:
			return folder / ".." / folder.filename() / "." / game.filename();
		case 3:
			return "game.a26";
		default:
			return game;
		}
	}

	std::vector<std::string> randomInstalled(const std::string& emulator)
	{
		const std::string program = (root / "installed" / emulator).string();
		// these ones gave the variables before the arguments: without an application, the result is as wrong but not the same
		const bool isLate = std::set<std::string>{ "rpcs3", "eden", "fritchii" }.contains(emulator);
		switch (generator() % 6)
		{
		case 0:
			return { program, "--option" };
		case 1:
			return { "flatpak", "run", "--branch=stable", "org." + emulator, "--other" };
		case 2:
			return { (root / "bin" / "flatpak").string(), "run", "org." + emulator };
		case 3:
			return isLate ? std::vector<std::string>() : std::vector<std::string>{ "flatpak", "run", "--only-options" };
		case 4:
			return { "/removed/" + emulator };
		default:
			return {};
		}
	}

	// What RetroArch needs more than the others
	void addRetroArch(LaunchContext& ctx)
	{
		ctx.game.system = pick({ "snes", "snes-msu1", "sgb-msu1", "nes", "gb", "gbc", "gba", "sgb", "n64", "n64dd", "dreamcast", "naomi", "naomi2", "atomiswave", "megadrive", "genesis", "megacd", "segacd", "mastersystem", "megadrive-msu", "sega32x", "saturn", "psx", "neogeo", "neogeocd", "atari800", "atari5200", "dos", "msx", "msx1", "msx2", "msx2+", "colecovision", "amiga500", "amiga1200", "amigacd32", "amigacdtv", "c64", "" });
		ctx.core = oneIn(30) ? pick({ "", "unknown", "not-installed" }) : cores[generator() % cores.size()];
		if (!oneIn(4))
			ctx.paths.cores = root / "cores";
		ctx.paths.videoFilters = { root / "none", root / "filters" };
		ctx.paths.shaders = { root / "none", root / "shaders" };
		if (oneIn(2))
			ctx.paths.decorations.push_back(root / "sets");
		ctx.saveState.autoSave = oneIn(3);
		if (oneIn(2))
			ctx.currentSlot = static_cast<int>(generator() % 5);
		if (oneIn(3))
			ctx.netplay = Netplay{ static_cast<Netplay::Mode>(generator() % 3), pick({ "", "192.168.1.2" }), 55435, pick({ "", "secret" }), pick({ "", "123" }), pick({ "", "Ken #7K3F" }), oneIn(2), pick({ "", "relay.example.org|55435" }), static_cast<uint16_t>(oneIn(2) ? 0 : generator() % 200) };
		if (oneIn(3))
			ctx.challenge = Challenge{ static_cast<int>(generator() % 65536), randomOptions(), pick({ "challenges", "versus" }) };
		if (oneIn(2))
			ctx.installedEmulators["retroarch"] = randomInstalled("retroarch");
	}

	LaunchContext randomLaunch(const std::string& emulator)
	{
		// the old code of these ones refused an empty path
		const bool needsScreenshots = std::set<std::string>{ "xemu", "mupen64plus", "azahar", "pcsx2", "duckstation", "eden", "fritchii" }.contains(emulator);
		LaunchContext ctx;
		ctx.emulator = emulator;
		ctx.game.rom = randomGame();
		ctx.game.system = pick({ "msx1", "msx2+", "spectravideo", "c64", "c128", "vic20", "pet", "plus4", "n64", "n64dd", "megadrive", "" });
		if (emulator == "dolphin")
			ctx.game.system = pick({ "gamecube", "gamecube", "wii", "wii", "wii", "psx" });
		ctx.core = pick({ "", "", "x64", "x128", "xvic", "rice", "mupen64plus" });
		ctx.settings = Settings(randomOptions(), randomOptions(), randomOptions());
		for (size_t count = generator() % (oneIn(4) ? 11 : 4); count > 0; --count)
			ctx.controllers.push_back(randomPad());
		ctx.paths.bios = root / "bios";
		ctx.paths.saves = oneIn(4) ? root / "bios" / ".." / "saves" : root / "saves";
		ctx.paths.screenshots = !needsScreenshots && oneIn(4) ? fs::path() : root / "shots" / "";
		ctx.paths.emulatorConfigs = root / "configs";
		ctx.paths.cache = root / "cache";
		if (!oneIn(3))
			ctx.paths.decorations = { root / "none", root / "bezels" };
		if (oneIn(3))
			ctx.saveState.slot = static_cast<int>(generator() % 12) - 1;
		if (oneIn(3))
			ctx.saveState.file = root / "saves" / "n64" / "Mario.st0";
		if (oneIn(2))
			ctx.installedEmulators[emulator] = randomInstalled(emulator);
		ctx.installedEmulators["other"] = { "/bin/true" };
		if (isRetroArch(emulator))
			addRetroArch(ctx);
		ctx.screenWidth = oneIn(3) ? 0 : std::array{ 1920, 400, 1366 }[generator() % 3];
		ctx.screenHeight = oneIn(3) ? 0 : 1080;
		ctx.architecture = oneIn(8) ? Architecture::AArch64 : Architecture::X86_64;
		return ctx;
	}

	// What the emulators find before the game, so that both codes start from the same files. An empty one is a folder.
	using Files = std::map<std::string, std::string>;

	const std::string bigFile = "4 MB";   // written without its zeros

	// The size of a picture and the place that it leaves for the game
	std::string randomInfo()
	{
		std::string text = "{ ";
		for (const char* key : { "width", "height", "left", "top", "right", "bottom" })
		{
			const bool isSize = key[0] == 'w' || key[0] == 'h';
			const int size = isSize ? 1000 + static_cast<int>(generator() % 3000) : static_cast<int>(generator() % 900);
			if (!oneIn(40))
				text += "\"" + std::string(key) + "\"" + pick({ ":", ": ", " :\n\t" }) + pick({ "", "", "", "", "", "", "+", "-" }) + std::to_string(size) + pick({ ", ", ",\n", ".5, " });
		}
		return text + pick({ "}", "", "\"opacity\": 1}" });
	}

	Files randomFiles()
	{
		const std::string toml = "[input.bindings]\nport3 = \"old\"\n\n[net]\nother = 1\n[Instance0.Joystick]\nA = 9\n[3D]\nRenderer = 7\n";
		Files files = { { "bios/", "" } };
		const auto add = [&files](const std::string& name, const std::string& text)
		{
			if (oneIn(2))
				files[name] = text;
		};
		add("configs/scummvm/scummvm.ini", pick({ "[scummvm]\ngui_browser_native=true\nother = 1\n", "[monkey]\npath=/a\n" }));
		add("configs/dosbox/DOSBox-Staging.conf", "x");
		add("configs/xemu/xemu.toml", toml);
		add("configs/melonds/melonDS/melonDS.toml", toml);
		add("configs/vita3k/config.yml", "---\nlle-modules:\n  - libfoo\nbackend-renderer: Vulkan\nv-sync:\n  a: 1\n...\n");
		add("configs/vita3k/gui-configs/CurrentSettings.ini", "[MainWindow]\nwarnAdminPrivileges=true\nx=1\n");
		add("configs/shadps4/shadPS4/config.json", pick({ R"({"General": {"volume": 80, "install_dirs": [1, 2]}, "Keys": "kept"})", R"({"General": 5, "GPU": [1]})", "[1]", "{", "" }));
		for (const char* name : { "bios7.bin", "bios9.bin", "firmware.bin", "mcpx_1.0.bin", "Complex_4627.bin", "xbox_hdd.qcow2", "Cerbios.bin" })
			if (!oneIn(10))
				files[std::string("bios/") + name] = name;
		for (const char* name : { "tos104fr.img", "tos100.img", "tos162us.img", "etos512us.img", "etos256fr.img", "tos404de.img" })
			if (oneIn(3))
				files[std::string("bios/") + name] = name;
		add("configs/hatari/hatari.cfg", "[Joystick0]\nnJoyId = 2\n\n[Joystick3]\nnJoyId = 2\nx = 1\n[Screen]\nnMode = 1\n");
		add("configs/redream/redream.cfg", pick({ "volume=50\nres=1\n\nport0=dev:9\nprofile3=x\nno sign\r\n=x\nlast=1", "" }));
		add("configs/redream/redream", pick({ "#!/bin/sh\n", "#!/bin/zz\n", "old" }));
		add("configs/xenia-edge/Xenia/xenia-edge.config.toml", "[HID]\nhid = \"any\"\nother = 1\n[GPU]\nx = 2 # comment\n");
		add("configs/vice/vicerc", "[C64SC]\nSidModel=1\n[C128]\nJoyDevice1=9\n");
		add("configs/mupen64plus/mupen64plus.cfg", "[Core]\nVersion = 1.01\nR4300Emulator = 1\n[Input-SDL-Control2]\nA Button = \"x\"\n");
		for (const char* name : { "bios/ps2/scph3.bin", "bios/ps2/scph1.bin", "bios/scph2.bin", "bios/ps2/readme" })
			if (oneIn(3))
				files[name] = std::string(name).ends_with("me") ? "x" : bigFile;
		for (const char* name : { "SCPH101.bin", "scph5501.bin", "scph1002.BIN", "scph102b.bin", "scph7003.bin", "PSXONPSP660.bin", "psx/ps1_rom.bin", "psx/scph5500.bin" })
			if (oneIn(5))
				files[std::string("bios/") + name] = name;
		add("configs/pcsx2/PCSX2/inis/PCSX2.ini", pick({ "[UI]\nMainWindowGeometry = x\nz = 1\n[Filenames]\nBIOS = scph3.bin\n[Pad3]\nType = x\n[Folders]\nSaveStates = a\n", "[Hotkeys]\nResetVM = x\n[Filenames]\nBIOS = ../scph2.bin\n" }));
		add("configs/duckstation/duckstation/settings.ini", "[Pad1]\nType = Old\nz = 1\n[Display]\nScaling = Old\n[BIOS]\nPathPAL = old.bin\n[Hotkeys]\nx = y\n");
		add("configs/ppsspp/ppsspp/PSP/SYSTEM/ppsspp.ini", "[Network]\nproAdhocServer = old\n[Graphics]\nx = 1\n");
		add("configs/ppsspp/ppsspp/PSP/SYSTEM/controls.ini", "[ControlMapping]\nCross = 1-1\nz = 2\n");
		if (oneIn(4))
			files["configs/ppsspp/ppsspp/PSP/SAVEDATA/"] = "";
		add("configs/azahar/azahar-emu/qt-config.ini", pick({ "[Controls]\nprofiles\\size=2\nprofile=1\n", "[UI]\nfullscreen=false\nfullscreen\\default=true\n" }));
		add("configs/ymir/Ymir.toml", "ConfigVersion = 4\n\n[Input.Port2]\nPeripheralType = \"AnalogPad\"\nDevicePath = \"x\"\n\n[Input.Port2.AnalogPad.Binds]\nA = [ \"old\" ]\n");
		add("configs/supermodel/Config/Games.xml", pick({ "old", "recent" }));
		add("configs/supermodel/Config/Supermodel.ini", "[ Global ]\nInputStart2 = x\n\n[ vf3 ]\nInputSystem = sdl\n");
		add("configs/retroarch/retroarch.cfg", pick({ "menu_driver = \"ozone\"\nvideo_filter = \"x\"\ninput_player1_a = \"x\"\ninput_enable_hotkey_axis = \"+1\"\ninput_rewind_axis = \"+2\"\ninput_libretro_device_p9 = \"1\"\naspect_ratio_index = \"4\"\n", "# comment\r\nvideo_driver=gl\r\n = x\nno value\na = b = \"c\"\nvideo_driver = \"twice\"\nq = \"\n \tz\t=\t\"\xff\" ", "" }));
		add("configs/retroarch/retroarch-core-options.cfg", "hatarib_hardimg = \"old\"\nstella_filter = \"mine\"\nother = \"1\"\n");
		for (const char* name : { "neogeo.cfg", "snes.cfg", "dos.cfg", ".cfg", "gb/a.rom.cfg", "snes/game.a26.cfg", "neogeo/Game.ZAR.cfg" })
			if (oneIn(3))
				files[std::string("configs/retroarch/") + name] = "x = \"1\"\n";
		for (const char* name : { "JiffyDOS_1541-II.bin", "JiffyDOS_1571_repl310654.bin", "JiffyDOS_1581.bin", "JiffyDOS_C64.bin", "JiffyDOS_SX-64.bin", "JiffyDOS_C128.bin" })
			if (!oneIn(12))
				files[std::string("bios/vice/") + name] = "x";
		if (oneIn(4))
			files[pick({ "bios/hatarib/hdd", "bios/hatarib/hdd/", "bios/hatarib/hdd/a" })] = "";
		for (const char* name : { "default/systems/snes", "default/systems/neogeo", "default/default", "4/games/gb/monkey", "4/default" })
			if (oneIn(2))
			{
				files[std::string("sets/") + name + pick({ ".png", ".cfg" })] = "overlay0_overlay = \"picture.PNG\"\n";
				if (!oneIn(4))
					files[std::string("sets/") + name + pick({ ".info", ".Info" })] = randomInfo();
			}
		add("sets/default/systems/picture.PNG", "x");
		if (oneIn(2))
			files["sets/default/systems/picture.info"] = randomInfo();
		add("bios/switch/prod.keys", "keys");
		if (oneIn(5))
			files["saves/switch/eden/keys/prod.keys"] = "own keys";
		add("configs/eden/eden/qt-config.ini", "[Controls]\nplayer_0_type=3\nplayer_0_type\\default=true\nx=1\n[UI]\ntheme=dark\n");
		add("configs/fritchii/fritchii/qt-config.ini", "[UI]\nfullscreen=false\n");
		add("bios/keys.txt", "keys");
		if (oneIn(3))
			files["bios/cemu/keys.txt"] = "keys";
		add("configs/cemu/Cemu/settings.xml", pick({ "<?xml version=\"1.0\"?>\n<!-- mine -->\n<content><!-- a --><GamePaths><x/><Entry>/elsewhere</Entry></GamePaths><Graphic><api>0</api><Shaders>x &amp; y</Shaders></Graphic></content>\n", "<content><check_update>true</check_update><Audio><api>1</api>", "not xml" }));
		add("configs/cemu/Cemu/controllerProfiles/controller5.xml", "old");
		add("bios/PS3UPDAT.PUP", "pup");
		add("bios/ps3/PS3UPDAT.PUP", "pup");
		add("configs/rpcs3/rpcs3/dev_flash/vsh/etc/version.txt", "release:04.92\n");
		add("configs/rpcs3/rpcs3/config.yml", pick({ "Core:\n  PPU Decoder: Interpreter\n  Libraries Control: []\nVideo:\n  VSync: true\n  Vulkan:\n    Asynchronous Texture Streaming 2: true\n    Adapter: \"\"\nVFS:\n  /dev_hdd0/: /old/\n  $(EmulatorDir): \"\"\n  Enable /host_root/: false\nSystem:\n  Console PSID: 1\n", "Input/Output:\n  Move: Gun\n  Camera: Fake\nCore: 5\n" }));
		add("configs/rpcs3/rpcs3/GuiConfigs/CurrentSettings.ini", "[main_window]\ninfoBoxEnabledWelcome=true\nx=1\n");
		add("saves/ps3/dev_hdd0/game/NPUB30001/USRDIR/EBOOT.BIN", "x");
		add("configs/dolphin/Config/Dolphin.ini", "[General]\nAutoIncrementSlot = True\n[Interface]\nThemeName = Clean\n[Display]\nRenderToMain = True\n");
		add("configs/dolphin/Config/GFX.ini", "[Enhancements]\nPostProcessingShader = mine\nForceTrueColor = False\n[Hacks]\nBBoxEnable = True\n");
		add("configs/dolphin/Config/GCPadNew.ini", "[GCPad1]\nButtons/A = x\nz = 1\n[GCPad4]\nDevice = old\n");
		add("configs/dolphin/Config/WiimoteNew.ini", "[Wiimote2]\nSource = 1\nz = 1\n[BalanceBoard]\nSource = 0\n");
		if (oneIn(3))
			files[pick({ "configs/dolphin/GC/EUR/IPL.bin", "configs/dolphin/GC/IPL.bin" })] = "ipl";
		for (const char* folder : { "GCPad", "Wiimote" })
			for (const char* name : { "a.ini", "B.ini", "c.txt" })
				if (oneIn(2))
				{
					const std::string device = pick({ "SDL", "evdev" }) + "/" + pick({ "0", "1", "02", "x", "" }) + "/" + pick({ "Pad", "Pad, two", "Pad. two", "N64 Controller", "" });
					files[std::string("configs/dolphin/Profiles/") + folder + "/" + name] = "[Profile]\nButtons/A = `Button S`\nDevice = " + device + "\nIMU/Up = `" + device + " Motion:Y+` | `evdev/2/Pad`\n";
				}
		add("saves/psvita/ux0/app/PCSG00004/", "");
		add("saves/xbox/xbox_hdd.qcow2", "mine");
		add("saves/xbox/xemu_eeprom.bin", std::string(oneIn(4) ? 20 : 256, 'x'));
		if (oneIn(10))
			std::erase_if(files, [](const auto& file)
			    { return file.first.starts_with("saves/"); });
		if (oneIn(10) && !files.contains("saves/xbox/xbox_hdd.qcow2"))
			files["saves/xbox/xbox_hdd.qcow2/"] = "";   // in the way of the copy
		if (oneIn(12))
		{
			std::erase_if(files, [](const auto& file)
			    { return file.first.starts_with("saves/"); });
			files["saves"] = "a file where a folder must be";
		}
		return files;
	}

	void prepareFiles(const Files& files)
	{
		for (const char* folder : { "configs", "saves", "bios", "shots", "cache", "sets" })
			fs::remove_all(root / folder);
		for (const auto& [name, text] : files)
			if (name.ends_with('/'))
				fs::create_directories(root / name);
			else
			{
				write(root / name, text);
				if (text == bigFile)
					fs::resize_file(root / name, 4 * 1024 * 1024);
				if (text == "old")
					fs::last_write_time(root / name, fs::file_time_type::clock::now() - std::chrono::hours(1000));
			}
	}

	std::string describeFile(const fs::directory_entry& entry)
	{
		if (entry.is_symlink())
			return "-> " + fs::read_symlink(entry.path()).string();
		if (entry.is_directory())
			return "";
		return entry.file_size() > 1024 * 1024 ? "big" : read(entry.path());
	}

	std::string describeFiles()
	{
		Files files;
		for (const char* folder : { "configs", "saves", "bios", "shots", "cache", "sets" })
			if (fs::is_directory(root / folder))
				for (const auto& entry : fs::recursive_directory_iterator(root / folder))
					files[entry.path().string()] = describeFile(entry);
		std::string result;
		for (const auto& [name, text] : files)
			result += "== " + name + "\n" + text + "\n";
		return result;
	}

	// The whole result as a text, that is easy to compare and to read
	template <typename Start>
	std::string describe(const LaunchContext& ctx, const Start& start)
	{
		std::string result;
		try
		{
			const Command command = start(ctx);
			for (const std::string& argument : command.argv)
				result += "[" + argument + "]\n";
			for (const auto& [name, value] : command.env)
				result += name + "=" + value + "\n";
			result += command.workingDirectory.string() + (command.closeOnHotkey ? " hotkey\n" : "\n");
			result += command.bezelOverlay.string() + "\n";
			for (const std::vector<std::string>& before : command.before)
				for (const std::string& argument : before)
					result += "before [" + argument + "]\n";
		}
		catch (const LaunchError& error)
		{
			result = std::to_string(error.exitCode());
			if (error.code() != ErrorCode::InvalidConfiguration)   // this one has the message of the system
				result += error.what();
		}
		return result + "\n" + describeFiles();
	}

	std::set<std::string> chosen;   // empty for all of them

	// xemu makes its EEPROM while the first game runs
	void play()
	{
		if (fs::is_directory(root / "saves" / "xbox") && !fs::exists(root / "saves" / "xbox" / "xemu_eeprom.bin"))
			write(root / "saves" / "xbox" / "xemu_eeprom.bin", std::string(256, 'y'));
	}

	template <typename Generator>
	void compare(const std::string& emulator, std::map<std::string, int>& started)
	{
		// the program can be given the emulators to compare: several of them run at the same time
		if (!chosen.empty() && !chosen.contains(emulator))
			return;

		const LaunchContext ctx = randomLaunch(emulator);
		const Files files = randomFiles();
		setenv("PATH", (oneIn(8) ? root / "none" : root / "bin").c_str(), 1);
		if (oneIn(2))
			setenv("DISPLAY", ":0", 1);
		else
			unsetenv("DISPLAY");
		setenv("XDG_CONFIG_HOME", pick({ (root / "own").string().c_str(), "relative", "" }).c_str(), 1);
		setenv("ES_LIBRETRO_CORES_DIR", oneIn(3) ? ("::" + (root / "none").string() + ":" + (root / "cores").string()).c_str() : "", 1);
		setenv("LANG", pick({ "fr_FR.UTF-8", "pt_BR", "zh_TW.UTF-8", "ja_JP.UTF-8", "C", "" }).c_str(), 1);

		prepareFiles(files);
		const std::string expected = describe(ctx, [](const LaunchContext& c)
		    {
			    const Command command = Generator().configure(c);
			    play();
			    Generator().cleanup(c);
			    return command; });
		prepareFiles(files);
		const std::string result = describe(ctx, [](const LaunchContext& c)
		    {
			    Launch launch(c);
			    const Command command = launch.prepare();
			    play();
			    launch.finish();
			    return command; });
		CHECK(result == expected, expected + "---- Rust:\n" + result);
		started[emulator] += expected.starts_with('[') ? 1 : 0;
	}
}   // namespace

int main(int argc, char** argv)
{
	chosen.insert(argv + 1, argv + argc);
	std::string folder = (fs::temp_directory_path() / "es-launch-parity-XXXXXX").string();
	if (mkdtemp(folder.data()) == nullptr)
		return 1;
	root = folder;
	fs::current_path(root);
	for (const char* name : { "stella", "scummvm", "flatpak", "melonDS", "shadPS4", "vita3k", "xemu", "hatari", "redream", "xenia-edge", "mupen64plus", "openmsx", "x64sc", "x64", "x128", "xvic", "xpet", "xplus4", "azahar-qt", "duckstation", "pcsx2-qt", "PPSSPPQt", "Supermodel", "ymir", "cemu", "dolphin-emu", "eden", "lichii", "rpcs3", "retroarch" })
		write(root / "bin" / name, "#!/bin/sh\n", true);
	write(root / "bin" / "dosbox-staging", "not a program");
	write(root / "bin" / "dosbox", "#!/bin/sh\n", true);
	for (const char* name : { "stella", "scummvm", "dosbox_staging", "melonds", "shadps4", "vita3k", "xemu", "hatari", "redream", "xenia-edge", "mupen64plus", "openmsx", "vice", "azahar", "duckstation", "pcsx2", "ppsspp", "supermodel", "ymir", "cemu", "dolphin", "eden", "fritchii", "rpcs3", "retroarch" })
		write(root / "installed" / name, "#!/bin/sh\n", true);
	write(root / "bin" / "Config" / "Games.xml", "<games/>");
	for (std::string core : cores)
	{
		std::ranges::replace(core, '-', '_');
		write(root / (oneIn(8) ? "own/retroarch/cores" : "cores") / (core + "_libretro.so"), "");
	}
	fs::create_directories(root / "cores" / "info");
	for (const char* name : { "filters/crt.filt", "filters/scanlines.filt", "shaders/crt.slangp", "shaders/crt.glslp", "shaders/scanlines.glslp", "shaders/h.slangp" })
		write(root / name, "x");
	write(root / "bin" / "Config" / "Supermodel.ini", "[ Global ]\nFullScreen = 0\n\n[ vf3 ]\nx = 1\n");
	for (const char* name : { "default_standalone/default.png", "default/systems/megadrive.png", "thebezelproject/vf3.cfg", "4/default.png" })
		write(root / "bezels" / name, "x");

	readOptions("stella_", { "video", "vsync", "tv_filter", "scanlines", "interpolation", "aspect", "stereo", "volume" });
	readOptions("scumm_", { "scale", "scaler_mode", "stretch", "renderer", "language", "subtitles", "music_volume", "sfx_volume", "speech_volume" });
	readOptions("melonds_", { "framerate", "console", "renderer", "vsync", "resolution", "polygons", "cheats", "use_fw_settings", "language", "day", "month", "scaling", "dual_screen", "osd", "rotation", "screenswap", "layout", "screensizing" });
	readOptions("shadps4_", { "show_fps", "neo_mode", "console_lang", "fsr", "rcas", "hdr", "present_mode", "vblank_freq", "copy_gpu_buffers", "readbacks_mode", "dma", "pipeline_cache", "logging" });
	readOptions("vita3k_", { "gfxbackend", "resolution", "vsync", "anisotropic", "filter", "surface", "sync", "hd_pixel", "accuracy", "texture", "shader", "mapping", "system_language" });
	readOptions("xemu_", { "bios", "language", "bootanim", "memory", "use_dsp", "api", "filtering", "render", "fullscreen_exclusive", "vsync", "show_menubar", "scaling", "aspect", "networktype", "udpremote", "udpbind" });

	readOptions("", { "model", "language", "ram", "showFPS", "ratio", "incrementalsavestates", "noborder", "vice.C64SC.SidModel", "vice.C128.x", "vice.x", "vice..x", "vice.x.", "mupen64plus.Core.R4300Emulator", "mupen64plus.a.b.c" });
	readOptions("hatari_", { "drive", "statusbar", "cpu_clock", "frameskip", "monitor", "sound", "fast_forward" });
	readOptions("redream", { "Resolution", "Ratio", "FrameSkip", "Vsync", "Render", "Region", "Language", "Broadcast", "Cable" });
	readOptions("xenia_edge_", { "guest_refresh_rate", "resolution_scale", "apu", "disable_context_promotion", "license", "resolution", "country", "language", "widescreen", "postprocess_scaling_and_sharpening", "postprocess_antialiasing", "postprocess_ffx_cas_additional_sharpness", "postprocess_ffx_fsr_sharpness_reduction", "patches", "vsync_fps", "render_target_path", "occlusion_query", "precise_interpolation", "async_shader_compilation", "limit_hard", "limit_render_to_texture", "limit_soft", "limit_soft_lifetime", "deadzone_left", "deadzone_right", "vibration", "cache", "achievement", "vsync" });
	readOptions("mupen64plus_", { "DisableExtraMem", "AudioSync", "AudioBuffer", "ratio", "Mipmapping", "Anisotropic", "AntiAliasing", "NativeResFactor", "LoadHiResTextures", "TextureEnhancement", "frameskip", "fb_read_always", "cheats" });
	readOptions("mupen64-", { "controller1", "sensitivity1", "deadzone1", "controller2", "sensitivity2", "deadzone2" });
	readOptions("vice_", { "sid_model", "drive_type", "true_drive", "video_filter", "swap_joysticks" });
	readOptions("openmsx_", { "machine", "disk", "fullscreen", "scale", "scanlines", "loading" });
	readOptions("", { "adhoc_port_offset", "adhoc_server", "anisotropic_filtering", "autoframeskip", "autosave", "azahar_accurate_multiplication", "azahar_async_presentation", "azahar_async_shader_compilation", "azahar_audio_stretching", "azahar_cpu_clock", "azahar_custom_textures", "azahar_graphics_api", "azahar_is_new_3ds", "azahar_large_screen_proportion", "azahar_resolution_factor", "azahar_screen_layout", "azahar_texture_filter", "azahar_use_disk_shader_cache", "azahar_use_hw_shader", "azahar_use_shader_jit", "azahar_use_vsync", "buffer_graphics", "crosshairs", "crt_colour", "curves_quality", "disable_culling", "duckstation_60hz", "duckstation_Controller1", "duckstation_Controller2", "duckstation_CropMode", "duckstation_PatchFastBoot", "duckstation_antialiasing", "duckstation_audio_mode", "duckstation_boot_without_sbi", "duckstation_cd_speed", "duckstation_cheats", "duckstation_clocking", "duckstation_custom_textures", "duckstation_digitalmode", "duckstation_dithering", "duckstation_executionmode", "duckstation_gfxbackend", "duckstation_hrr", "duckstation_integer", "duckstation_interlacing", "duckstation_linear", "duckstation_ofp", "duckstation_osd", "duckstation_overclock", "duckstation_pgxp", "duckstation_pgxp_depth", "duckstation_ratio", "duckstation_region", "duckstation_resolution_scale", "duckstation_rewind", "duckstation_stretch", "duckstation_texture_filtering", "duckstation_threadedpresentation", "duckstation_truecolour", "duckstation_vsync", "duckstation_widescreen_hack", "duplicate_frames", "enable_cheats", "forceFeedback", "frameskip", "fullboot", "gfxbackend", "graphics_backend", "hardware_tessellation", "internal_resolution", "lan_adhoc_mode", "lazy_texture_caching", "m3_audio_channels", "m3_no_white_flash", "m3_outputs", "m3_outputs_lf", "m3_outputs_tcp", "m3_outputs_udp", "m3_renderscale", "m3_scsp", "m3_stretch", "m3_supersampling", "m3_true_hz", "m3_vsync", "m3_wideScreen", "msaa", "netplay.nickname", "network_enable", "pcsx2_EnableWideScreenPatches", "pcsx2_anisotropic_filtering", "pcsx2_bilinear_filtering", "pcsx2_blending", "pcsx2_blur", "pcsx2_cheats", "pcsx2_crop_overscan", "pcsx2_deinterlacing", "pcsx2_dithering", "pcsx2_eecyclerate", "pcsx2_fastboot", "pcsx2_fmv_ratio", "pcsx2_fxaa", "pcsx2_gfxbackend", "pcsx2_interlacing_patches", "pcsx2_mipmapping", "pcsx2_multitap", "pcsx2_osd_messages", "pcsx2_osd_messages_position", "pcsx2_osd_performance_position", "pcsx2_ratio", "pcsx2_resolution", "pcsx2_scaling", "pcsx2_shaderset", "pcsx2_texture_filtering", "pcsx2_texture_loading", "pcsx2_texture_replacements", "pcsx2_trilinear_filtering", "pcsx2_vsync", "pcsx2_vuthread", "ppcFreq", "quadRendering", "retroachievements", "retroachievements.challenge_indicators", "retroachievements.encore", "retroachievements.hardcore", "retroachievements.leaderboards", "retroachievements.token", "retroachievements.unofficial", "retroachievements.username", "rewind", "skip_buffer_effects", "skip_gpu_readbacks", "smart_2d", "software_skinning", "texture_deposterize", "texture_filtering", "texture_scaling_level", "texture_scaling_type", "upnp_enable", "upscale_mode", "vsync", "ymir_aspect", "ymir_backup_ram_per_game", "ymir_integer_scaling", "ymir_interlace", "ymir_meshes", "ymir_peripheral_p1", "ymir_peripheral_p2", "ymir_rotation", "ppsspp.CPU.CPUCore", "ppsspp.x", "ppsspp.Graphics.FrameSkip" });
	readOptions("", { "ShowDpMsg", "anisotropic_filtering", "antialiasing", "cemu_aspect", "cemu_async", "cemu_audio_channels", "cemu_console_language", "cemu_controller_combination", "cemu_downscale", "cemu_gamepad", "cemu_gfxbackend", "cemu_gx2drawdone", "cemu_notifications", "cemu_overlay", "cemu_rumble", "cemu_upscale", "cemu_vk_barriers", "cemu_vsync", "controller_mode", "deadzone_1", "deadzone_2", "dolphin_SkipIPL", "dolphin_aspect_ratio", "dolphin_port_1_type", "dolphin_port_3_type", "dolphin_shaderset", "dplii", "dual_core", "eden_accuracy", "eden_antialiasing", "eden_backend", "eden_docked", "eden_ratio", "eden_resolution", "eden_rumble", "eden_rumble2", "eden_scaling", "eden_vsync", "emulatedwiimotes", "enable_cheats", "enable_fastdisc", "enable_mmu", "fritchii_accuracy", "fritchii_antialiasing", "fritchii_backend", "fritchii_docked", "fritchii_ratio", "fritchii_resolution", "fritchii_rumble", "fritchii_rumble1", "fritchii_scaling", "fritchii_vsync", "gamecube_language", "gfxbackend", "gpu_sync", "hires_textures", "incrementalsavestates", "internal_resolution", "jsgate_size_1", "jsgate_size_2", "manual_texture_sampling", "perf_hacks", "retroachievements", "retroachievements.challenge_indicators", "retroachievements.encore", "retroachievements.hardcore", "retroachievements.leaderboards", "retroachievements.token", "retroachievements.unofficial", "retroachievements.username", "retroachievements.verbose", "rpcs3_aa", "rpcs3_anisotropic", "rpcs3_async_texture", "rpcs3_audio_16bit", "rpcs3_audio_format", "rpcs3_audiobuffer", "rpcs3_audiobuffer_duration", "rpcs3_clocks_scale", "rpcs3_colorbuffers", "rpcs3_controller1", "rpcs3_controller2", "rpcs3_controller3", "rpcs3_controller4", "rpcs3_controller5", "rpcs3_controller6", "rpcs3_controller7", "rpcs3_crosshairs", "rpcs3_force_cpu_blit_emulation", "rpcs3_framelimit", "rpcs3_fsr_sharpening", "rpcs3_gfxbackend", "rpcs3_gui", "rpcs3_maxcpu_preemptcount", "rpcs3_num_compilers", "rpcs3_pad_mode", "rpcs3_ppudecoder", "rpcs3_ratio", "rpcs3_read_colorbuffers", "rpcs3_read_depth_buffers", "rpcs3_resolution_scale", "rpcs3_resolution_scale_threshold", "rpcs3_rsx", "rpcs3_rsx_fifo", "rpcs3_rumble1", "rpcs3_rumble2", "rpcs3_rumble3", "rpcs3_rumble4", "rpcs3_rumble5", "rpcs3_rumble6", "rpcs3_rumble7", "rpcs3_scaling", "rpcs3_shader", "rpcs3_shadermode", "rpcs3_sleep_timers_accuracy", "rpcs3_spublocksize", "rpcs3_spudecoder", "rpcs3_spuloopdetection", "rpcs3_sputhreads", "rpcs3_spuxfloataccuracy", "rpcs3_stretchdisplay", "rpcs3_strict", "rpcs3_thread_scheduler", "rpcs3_timestretch", "rpcs3_timestretch_threshold", "rpcs3_vertexcache", "rpcs3_vk_async_scheduler", "rpcs3_vsync", "rpcs3_write_depth_buffers", "rpcs3_zcull", "rumble", "sensorbar_position", "showFPS", "tv_mode", "ubershaders", "use_pad_profiles", "use_ssaa", "vbi_hack", "vsync", "wait_for_shaders", "widescreen_hack", "wii_language" });
	readOptions("", { "2d_color_mode", "3d_color_mode", "active_devices", "ai_service_enabled", "ai_service_pause", "ai_service_url", "ai_target_lang", "altlayout", "atari800_artifacting", "atari800_internalbasic", "atari800_ntscpal", "atari800_opt2", "atari800_resolution", "atari800_sioaccel", "atari800_system", "audio_driver", "audio_latency", "autosave", "beetle-saturn_crosshair", "beetle_psx_hw_Controller1", "beetle_psx_hw_Controller2", "beetle_psx_hw_cpu_dynarec", "beetle_psx_hw_cpu_freq_scale", "beetle_psx_hw_dynarec_invalidate", "beetle_psx_hw_frame_duping", "beetle_psx_hw_internal_resolution", "beetle_psx_hw_pgxp_mode", "beetle_psx_hw_skip_bios", "beetle_psx_hw_widescreen_hack", "bios_vj", "bluemsx_nospritelimits", "bsnes_hide_sgb_border", "bsnes_mode7_scale", "bsnes_mode7_supersample", "bsnes_mode7_wsMode", "bsnes_sgb_bios", "bsnes_video_filter", "c128_model", "c64_model", "controller", "controller1_dc", "controller1_dosbox_pure", "controller1_md", "controller1_ms", "controller1_nes", "controller1_pce", "controller1_pcsx", "controller1_puae", "controller1_saturn", "controller1_snes9x", "controller2_dc", "controller2_dosbox_pure", "controller2_md", "controller2_ms", "controller2_nes", "controller2_pcsx", "controller2_puae", "controller2_saturn", "controller2_snes9x", "controller3_snes9x", "controller4_dc", "cpu_compatibility", "cpu_multiplier", "cpu_overclock", "cpu_throttle", "disable_joystick", "disableautocontrollers", "fbneo-cpu-speed-adjust", "fbneo-frameskip", "fbneo-memcard-mode", "fbneo-neogeo-mode-switch", "fceumm_cropoverscan", "fceumm_nospritelimit", "fceumm_ntsc_filter", "fceumm_overclocking", "fceumm_palette", "fceumm_show_crosshair", "fceumm_sndquality", "frameskip_desmume", "frameskip_mgba", "frameskip_pcsx", "gb_bootloader", "gb_colorization", "gb_mix_frames", "gbc_color_correction", "gbcoloroption_gb", "gbcoloroption_gbc", "gfx_framerate", "gfxbackend", "gg_extra", "gpgx_blargg_filter_md", "gpgx_blargg_filter_ms", "gpgx_fm", "gpgx_no_sprite_limit", "gpgx_region", "gpu_software", "gun_cursor_md", "gun_cursor_ms", "gx_controller1_mapping", "gx_controller2_mapping", "gx_controller3_mapping", "gx_controller4_mapping", "gyro_sensitivity", "hatarib_borders", "hatarib_cpu", "hatarib_cpu_clock", "hatarib_drive", "hatarib_language", "hatarib_machine", "hatarib_memory", "hatarib_monitor", "hatarib_pause", "hatarib_ratio", "high_resolution", "hires_blend", "incrementalsavestates", "input_joypad_driver", "integerscale", "internal_resolution_desmume", "keyrah_mapping", "kronos_bandingmode", "kronos_language_id", "kronos_meshmode", "kronos_multitap", "kronos_resolution", "kronos_use_beetle_saves", "lcd_filter", "mame2003-plus_frameskip", "mame2003-plus_input_interface", "mame2003-plus_neogeo_bios", "mame2003-plus_tate_mode", "mame2003-plus_vector_resolution", "melonds_boot_directly", "melonds_console_mode", "melonds_language", "melonds_screen_layout", "melonds_touch_mode", "melonds_use_fw_settings", "melondsds_colour", "melondsds_console_mode", "melondsds_cursor", "melondsds_cursor_timeout", "melondsds_day", "melondsds_filtering", "melondsds_language", "melondsds_month", "melondsds_poygon", "melondsds_render_mode", "melondsds_resolution", "melondsds_show_bios", "melondsds_show_camera", "melondsds_show_layout", "melondsds_show_lid", "melondsds_show_mic", "melondsds_show_unsupported", "melondsds_touchmode", "mesen_fdsautoinsertdisk", "mesen_fdsfastforwardload", "mesen_hdpacks", "mesen_nospritelimit", "mesen_ntsc_filter", "mesen_overclock", "mesen_overclock_type", "mesen_palette", "mesen_ramstate", "mesen_region", "mesen_screenrotation", "mouse_speed", "multisampling", "multitap_mednafen", "multitap_yabasanshiro", "mupen64plus-169screensize", "mupen64plus-43screensize", "mupen64plus-BilinearMode", "mupen64plus-Framerate", "mupen64plus-MultiSampling", "mupen64plus-aspect", "mupen64plus-controller1", "mupen64plus-controller2", "mupen64plus-controller4", "mupen64plus-cpuCore", "mupen64plus-deadzone", "mupen64plus-pak1", "mupen64plus-pak2", "mupen64plus-pak4", "mupen64plus-parallel-rdp-upscaling", "mupen64plus-rdpPlugin", "mupen64plus-rspPlugin", "mupen64plus-sensitivity", "mupen64plus-txEnhancementMode", "mupen64plus-txFilterMode", "neocd_bios", "neocd_per_content_saves", "neocd_region", "neon_enhancement", "nestopia_blargg_ntsc_filter", "nestopia_cropoverscan", "nestopia_nospritelimit", "nestopia_palette", "nestopia_select_adapter", "nestopia_show_crosshair", "netplay.customserver", "netplay.frames", "netplay.nickname", "netplay.password", "netplay.port", "netplay.relay", "netplay.spectatepassword", "netplay_public_announce", "opera_nvram_storage", "overclock_superfx", "palettes", "parallel-n64-aspectratiohint", "parallel-n64-controller1", "parallel-n64-controller2", "parallel-n64-controller4", "parallel-n64-deadzone", "parallel-n64-filtering", "parallel-n64-pak1", "parallel-n64-pak2", "parallel-n64-pak4", "parallel-n64-screensize", "parallel-n64-sensitivity", "parallel-n64-upscaling", "pce_nospritelimit", "pcsx_rearmed_crosshair1", "pcsx_rearmed_crosshair2", "pcsx_rearmed_multitap", "pd_controller1_mapping", "pd_controller2_mapping", "pd_controller3_mapping", "pd_controller4_mapping", "pet_model", "picodrive_controller1", "picodrive_controller2", "picodrive_renderer", "picodrive_sprlim", "plus4_model", "pokemini_lcdfilter", "pokemini_lcdmode", "ppsspp_resolution", "preemptiveframes", "puae_cd32pad_options", "puae_cd_speed", "puae_cd_startup_delayed_insert", "puae_floppy_speed", "puae_model", "pure_auto_mapping", "pure_bootos_ramdisk", "pure_cpu_core", "pure_cpu_type", "pure_cycles", "pure_gravis", "pure_joystick_analog_deadzone", "pure_joystick_timed", "pure_keyboard_layout", "pure_machine", "pure_memory_size", "pure_midi", "pure_savestate", "pure_sblaster_type", "ratio", "reduce_slowdown", "reduce_sprite_flicker", "reicast_allow_service_buttons", "reicast_alpha_sorting", "reicast_anisotropic_filtering", "reicast_dsp", "reicast_frame_skipping", "reicast_internal_resolution", "reicast_language", "reicast_mipmapping", "reicast_native_depth_interpolation", "reicast_region", "reicast_texupscale", "reicast_widescreen_cheats", "reicast_widescreen_hack", "resolution_mode", "retroachievements", "retroachievements.challenge_indicators", "retroachievements.encore", "retroachievements.hardcore", "retroachievements.leaderboards", "retroachievements.password", "retroachievements.richpresence", "retroachievements.screenshot", "retroachievements.token", "retroachievements.unofficial", "retroachievements.username", "retroachievements.verbose", "retroarch.", "retroarch.menu_driver", "retroarch.video_driver", "retroarchcore.stella_filter", "retroarchcore.x", "rewind", "rumble_gain", "runahead", "screen_rotation_atomiswave", "screen_rotation_naomi", "screens_layout", "scummvm_analog_deadzone", "scummvm_gamepad_cursor_speed", "secondinstance", "sgb_borders", "sgx_nospritelimit", "shaderset", "show_bios_bootlogo", "skip_bios_mgba", "smooth", "snes9x_blargg_filter", "solar_sensor_level", "solarsensor", "stella_console", "stella_crop_hoverscan", "stella_crop_voverscan", "stella_filter", "stella_ntsc_aspect", "stella_paddle_analog_absolute", "stella_paddle_analog_deadzone", "stella_paddle_analog_sensitivity", "stella_paddle_joypad_sensitivity", "stella_paddle_mouse_sensitivity", "stella_pal_aspect", "stella_palette", "stella_phosphor", "stella_phosphor_blend", "stella_reload", "stella_stereo", "swanstation_Controller1", "swanstation_Controller2", "swanstation_Controller_ShowCrosshair", "swanstation_CropMode", "swanstation_PatchFastBoot", "swanstation_antialiasing", "swanstation_pgxp", "swanstation_resolution_scale", "swanstation_texture_filtering", "swanstation_widescreen_hack", "texture_scaling", "texture_smoothing", "tilt_sensitivity", "usefastblitter", "vic20_model", "vice_aspect_ratio", "vice_c128_ram_expansion_unit", "vice_external_palette", "vice_joyport", "vice_joyport_type", "vice_keyboard_pass_through", "vice_pet_external_palette", "vice_plus4_external_palette", "vice_ram_expansion_unit", "vice_retropad_options", "vice_vic20_external_palette", "vice_zoom_mode", "video_frame_delay_auto", "video_resolution", "video_standard", "video_threaded", "videofilters", "virtualjaguar_internal_resolution", "vrr_runloop_enable", "whdload", "wswan_rotate_display", "yabasanshiro_language", "yabasanshiro_rbg_resolution", "ym2413", "zoom_mode" });

	std::map<std::string, int> started;
	for (int i = 0; i < 1000; ++i)
	{
		compare<reference::StellaGenerator>("stella", started);
		compare<reference::DosboxStagingGenerator>("dosbox_staging", started);
		compare<reference::ScummVMGenerator>("scummvm", started);
		compare<reference::MelonDSGenerator>("melonds", started);
		compare<reference::ShadPS4Generator>("shadps4", started);
		compare<reference::Vita3KGenerator>("vita3k", started);
		compare<reference::XemuGenerator>("xemu", started);
		compare<reference::HatariGenerator>("hatari", started);
		compare<reference::RedreamGenerator>("redream", started);
		compare<reference::XeniaGenerator>("xenia-edge", started);
		compare<reference::Mupen64PlusGenerator>("mupen64plus", started);
		compare<reference::ViceGenerator>("vice", started);
		compare<reference::OpenMSXGenerator>("openmsx", started);
		compare<reference::YmirGenerator>("ymir", started);
		compare<reference::SupermodelGenerator>("supermodel", started);
		compare<reference::AzaharGenerator>("azahar", started);
		compare<reference::PpssppGenerator>("ppsspp", started);
		compare<reference::Pcsx2Generator>("pcsx2", started);
		compare<reference::DuckStationGenerator>("duckstation", started);
		compare<reference::CemuGenerator>("cemu", started);
		compare<reference::EdenGenerator>("eden", started);
		compare<reference::FritchiiGenerator>("fritchii", started);
		compare<reference::Rpcs3Generator>("rpcs3", started);
		compare<reference::DolphinGenerator>("dolphin", started);
		for (int j = 0; j < 2; ++j)   // it has many cores
		{
			compare<reference::retroarch::RetroArchGenerator>("retroarch", started);
			compare<reference::retroarch::RetroArchGenerator>("libretro", started);
		}
	}
	for (const auto& [emulator, count] : started)
	{
		std::printf("%s: %d games started\n", emulator.c_str(), count);
		CHECK(count > 200, emulator);
	}

	fs::current_path("/");
	fs::remove_all(root);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
