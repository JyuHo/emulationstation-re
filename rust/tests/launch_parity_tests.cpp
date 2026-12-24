// Compares the launch of made-up games in Rust with the C++ generators it replaced (reference/): the command, its
// environment and the files that are written. Built with -DES_TESTS=ON, run with ctest.

#include "es-launcher/LaunchError.h"
#include "es-launcher/Launcher.h"
#include "reference/AzaharGenerator.h"
#include "reference/DosboxStagingGenerator.h"
#include "reference/DuckStationGenerator.h"
#include "reference/HatariGenerator.h"
#include "reference/MelonDSGenerator.h"
#include "reference/Mupen64PlusGenerator.h"
#include "reference/OpenMSXGenerator.h"
#include "reference/Pcsx2Generator.h"
#include "reference/PpssppGenerator.h"
#include "reference/RedreamGenerator.h"
#include "reference/ScummVMGenerator.h"
#include "reference/ShadPS4Generator.h"
#include "reference/StellaGenerator.h"
#include "reference/SupermodelGenerator.h"
#include "reference/ViceGenerator.h"
#include "reference/Vita3KGenerator.h"
#include "reference/XemuGenerator.h"
#include "reference/XeniaGenerator.h"
#include "reference/YmirGenerator.h"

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

	Settings::Layer randomOptions()
	{
		Settings::Layer layer;
		for (const std::string& key : options)
			if (oneIn(4))
				layer[key] = pick({ "auto", "", "1", "0", "true", "off", "yes", "OpenGL", "50", "+5", "-3", ".5", "2.0", "a \"b\" \\c: #", "null", "fr", "1.5x", "16/9", "4/3", "n64", "High", "Low", "automatic", "1040ste_162", "falcon_auto", "ACSI", "hda", "50hz", "uncapped", "vk_x", "4-ssaa", "preload", "1-true", "x-normal", "1.7777", "false", "vulkan", "AnalogController", "NeGcon", "PlayStationMouse", "MissionStick", "8", "4", "10", "15", "net", "legacy", "host", "__manual__", "Auto (Match Window)", "none", "Cerbios.bin", "../x", "\xff caf\xc3\xa9" });
		return layer;
	}

	Controller randomPad()
	{
		Controller pad;
		pad.player = static_cast<int>(generator() % 3);
		pad.deviceIndex = static_cast<int>(generator() % 4) - 1;
		pad.guid = pick({ "030000004C05A1B2E60C000011810000", "030000005e0400008e02000010010000", "", "050000007e0500001920000001800000", "030000AB7e0500000920000011810000" });
		pad.name = pick({ "Pad", "Pad, two", "N64 Controller", "caf\xc3\xa9 \xff" });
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
		if (oneIn(8))
			fs::create_directories(folder / "dosbox.conf");   // not a file

		const fs::path game = folder / pick({ "monkey.scummvm", "Monkey.scummvm", "a.b.scummvm", ".scummvm", "game.a26", "Game.ZAR", ".zar", "Persona [PCSG00004].zip", "x [b] [PCSG00004].vpk", "eboot.bin", "Disk.HD", "Disk.gemdos", "Game.dsk", "Tape.cas", "Games.zip", "Two.openmsx", "Halo.xbox360", "Mario.z64", "Discs.m3u", "vf3.zip" });
		if (!oneIn(6))
			write(game, pick({ "", "  SCUMM:Monkey\r\n", "monkey", "not a game", "a:b:c", "\v\f x \t", "\xff", "one\ntwo", " //eboot.bin \r\nx", "a.dsk\r\n\n b.dsk\nc", "a.rom\nb.rom", "#x\n/bin/sh \r\n//none/a.cue\n\nb c.cue", "a.rom" }));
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
		switch (generator() % 6)
		{
		case 0:
			return { program, "--option" };
		case 1:
			return { "flatpak", "run", "--branch=stable", "org." + emulator, "--other" };
		case 2:
			return { (root / "bin" / "flatpak").string(), "run", "org." + emulator };
		case 3:
			return { "flatpak", "run", "--only-options" };
		case 4:
			return { "/removed/" + emulator };
		default:
			return {};
		}
	}

	LaunchContext randomLaunch(const std::string& emulator)
	{
		// the old code of these ones refused an empty path
		const bool needsScreenshots = std::set<std::string>{ "xemu", "mupen64plus", "azahar", "pcsx2", "duckstation" }.contains(emulator);
		LaunchContext ctx;
		ctx.emulator = emulator;
		ctx.game.rom = randomGame();
		ctx.game.system = pick({ "msx1", "msx2+", "spectravideo", "c64", "c128", "vic20", "pet", "plus4", "n64", "n64dd", "megadrive", "" });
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
		ctx.screenWidth = oneIn(3) ? 0 : 1920;
		ctx.screenHeight = oneIn(3) ? 0 : 1080;
		ctx.architecture = oneIn(8) ? Architecture::AArch64 : Architecture::X86_64;
		return ctx;
	}

	// What the emulators find before the game, so that both codes start from the same files. An empty one is a folder.
	using Files = std::map<std::string, std::string>;

	const std::string bigFile = "4 MB";   // written without its zeros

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
		for (const char* folder : { "configs", "saves", "bios", "shots", "cache" })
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
		for (const char* folder : { "configs", "saves", "bios", "shots", "cache" })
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
			result += command.bezelOverlay.string() + std::to_string(command.before.size());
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
	for (const char* name : { "stella", "scummvm", "flatpak", "melonDS", "shadPS4", "vita3k", "xemu", "hatari", "redream", "xenia-edge", "mupen64plus", "openmsx", "x64sc", "x64", "x128", "xvic", "xpet", "xplus4", "azahar-qt", "duckstation", "pcsx2-qt", "PPSSPPQt", "Supermodel", "ymir" })
		write(root / "bin" / name, "#!/bin/sh\n", true);
	write(root / "bin" / "dosbox-staging", "not a program");
	write(root / "bin" / "dosbox", "#!/bin/sh\n", true);
	for (const char* name : { "stella", "scummvm", "dosbox_staging", "melonds", "shadps4", "vita3k", "xemu", "hatari", "redream", "xenia-edge", "mupen64plus", "openmsx", "vice", "azahar", "duckstation", "pcsx2", "ppsspp", "supermodel", "ymir" })
		write(root / "installed" / name, "#!/bin/sh\n", true);
	write(root / "bin" / "Config" / "Games.xml", "<games/>");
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
