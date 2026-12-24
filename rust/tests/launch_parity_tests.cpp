// Compares the launch of made-up games in Rust with the C++ generators it replaced (reference/): the command, its
// environment and the files that are written. Built with -DES_TESTS=ON, run with ctest.

#include "es-launcher/LaunchError.h"
#include "es-launcher/Launcher.h"
#include "reference/DosboxStagingGenerator.h"
#include "reference/MelonDSGenerator.h"
#include "reference/ScummVMGenerator.h"
#include "reference/ShadPS4Generator.h"
#include "reference/StellaGenerator.h"
#include "reference/Vita3KGenerator.h"
#include "reference/XemuGenerator.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <random>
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
			options.push_back(emulator + "_" + name);
	}

	Settings::Layer randomOptions()
	{
		Settings::Layer layer;
		for (const std::string& key : options)
			if (oneIn(4))
				layer[key] = pick({ "auto", "", "1", "0", "true", "off", "yes", "OpenGL", "50", "+5", "-3", ".5", "2.0", "a \"b\" \\c: #", "null", "fr", "Cerbios.bin", "../x", "\xff caf\xc3\xa9" });
		return layer;
	}

	Controller randomPad()
	{
		Controller pad;
		pad.player = static_cast<int>(generator() % 3);
		pad.deviceIndex = static_cast<int>(generator() % 4) - 1;
		pad.guid = pick({ "030000005e0400008e02000010010000", "" });
		pad.name = pick({ "Pad", "Pad, two" });
		for (const char* name : { "a", "b", "select", "hotkey", "joystick1up", "l2", "up", "pageup" })
			if (!oneIn(4))
				pad.inputs[name] = { static_cast<InputBinding::Type>(generator() % 4), static_cast<int>(generator() % 5), oneIn(2) ? 1 : -1 };
		return pad;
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

		const fs::path game = folder / pick({ "monkey.scummvm", "Monkey.scummvm", "a.b.scummvm", ".scummvm", "game.a26", "Game.ZAR", ".zar", "Persona [PCSG00004].zip", "x [b] [PCSG00004].vpk", "eboot.bin" });
		if (!oneIn(6))
			write(game, pick({ "", "  SCUMM:Monkey\r\n", "monkey", "not a game", "a:b:c", "\v\f x \t", "\xff", "one\ntwo" }));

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
		LaunchContext ctx;
		ctx.emulator = emulator;
		ctx.game.rom = randomGame();
		ctx.settings = Settings(randomOptions(), randomOptions(), randomOptions());
		for (size_t count = generator() % 4; count > 0; --count)
			ctx.controllers.push_back(randomPad());
		ctx.paths.bios = root / "bios";
		ctx.paths.saves = oneIn(4) ? root / "bios" / ".." / "saves" : root / "saves";
		ctx.paths.screenshots = emulator != "xemu" && oneIn(4) ? fs::path() : root / "shots" / "";
		ctx.paths.emulatorConfigs = root / "configs";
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
			if (!oneIn(5))
				files[std::string("bios/") + name] = name;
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
		for (const char* folder : { "configs", "saves", "bios", "shots" })
			fs::remove_all(root / folder);
		for (const auto& [name, text] : files)
			if (name.ends_with('/'))
				fs::create_directories(root / name);
			else
				write(root / name, text);
	}

	std::string describeFiles()
	{
		Files files;
		for (const char* folder : { "configs", "saves", "bios", "shots" })
			if (fs::is_directory(root / folder))
				for (const auto& entry : fs::recursive_directory_iterator(root / folder))
					files[entry.path().string()] = entry.is_directory() ? "" : read(entry.path());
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

	// xemu makes its EEPROM while the first game runs
	void play()
	{
		if (fs::is_directory(root / "saves" / "xbox") && !fs::exists(root / "saves" / "xbox" / "xemu_eeprom.bin"))
			write(root / "saves" / "xbox" / "xemu_eeprom.bin", std::string(256, 'y'));
	}

	template <typename Generator>
	void compare(const std::string& emulator, std::map<std::string, int>& started)
	{
		const LaunchContext ctx = randomLaunch(emulator);
		const Files files = randomFiles();
		setenv("PATH", (oneIn(8) ? root / "none" : root / "bin").c_str(), 1);
		if (oneIn(2))
			setenv("DISPLAY", ":0", 1);
		else
			unsetenv("DISPLAY");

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

int main()
{
	std::string folder = (fs::temp_directory_path() / "es-launch-parity-XXXXXX").string();
	if (mkdtemp(folder.data()) == nullptr)
		return 1;
	root = folder;
	fs::current_path(root);
	for (const char* name : { "stella", "scummvm", "flatpak", "melonDS", "shadPS4", "vita3k", "xemu" })
		write(root / "bin" / name, "#!/bin/sh\n", true);
	write(root / "bin" / "dosbox-staging", "not a program");
	write(root / "bin" / "dosbox", "#!/bin/sh\n", true);
	for (const char* name : { "stella", "scummvm", "dosbox_staging", "melonds", "shadps4", "vita3k", "xemu" })
		write(root / "installed" / name, "#!/bin/sh\n", true);

	readOptions("stella", { "video", "vsync", "tv_filter", "scanlines", "interpolation", "aspect", "stereo", "volume" });
	readOptions("scumm", { "scale", "scaler_mode", "stretch", "renderer", "language", "subtitles", "music_volume", "sfx_volume", "speech_volume" });
	readOptions("melonds", { "framerate", "console", "renderer", "vsync", "resolution", "polygons", "cheats", "use_fw_settings", "language", "day", "month", "scaling", "dual_screen", "osd", "rotation", "screenswap", "layout", "screensizing" });
	readOptions("shadps4", { "show_fps", "neo_mode", "console_lang", "fsr", "rcas", "hdr", "present_mode", "vblank_freq", "copy_gpu_buffers", "readbacks_mode", "dma", "pipeline_cache", "logging" });
	readOptions("vita3k", { "gfxbackend", "resolution", "vsync", "anisotropic", "filter", "surface", "sync", "hd_pixel", "accuracy", "texture", "shader", "mapping", "system_language" });
	readOptions("xemu", { "bios", "language", "bootanim", "memory", "use_dsp", "api", "filtering", "render", "fullscreen_exclusive", "vsync", "show_menubar", "scaling", "aspect", "networktype", "udpremote", "udpbind" });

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
