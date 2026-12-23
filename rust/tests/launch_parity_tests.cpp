// Compares the launch of made-up games in Rust with the C++ generators it replaced (reference/): the command, its
// environment and the files that are written. Built with -DES_TESTS=ON, run with ctest.

#include "es-launcher/LaunchError.h"
#include "es-launcher/Launcher.h"
#include "reference/DosboxStagingGenerator.h"
#include "reference/ScummVMGenerator.h"
#include "reference/StellaGenerator.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <string>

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

	Settings::Layer randomOptions()
	{
		Settings::Layer options;
		for (const char* key : { "stella_video", "stella_vsync", "stella_tv_filter", "stella_scanlines", "stella_interpolation", "stella_aspect", "stella_stereo", "stella_volume",
		         "scumm_scale", "scumm_scaler_mode", "scumm_stretch", "scumm_renderer", "scumm_language", "scumm_subtitles", "scumm_music_volume", "scumm_sfx_volume", "scumm_speech_volume" })
			if (oneIn(3))
				options[key] = pick({ "auto", "", "1", "0", "true", "off", "yes", "opengl", "50", "\xff caf\xc3\xa9" });
		return options;
	}

	Controller randomPad()
	{
		Controller pad;
		pad.player = static_cast<int>(generator() % 3);
		pad.deviceIndex = static_cast<int>(generator() % 4) - 1;
		pad.guid = pick({ "030000005e0400008e02000010010000", "" });
		pad.name = pick({ "Pad", "Pad, two" });
		for (const char* name : { "a", "b", "select", "hotkey", "joystick1up", "l2" })
			if (!oneIn(4))
				pad.inputs[name] = { static_cast<InputBinding::Type>(generator() % 4), static_cast<int>(generator() % 5), oneIn(2) ? 1 : -1 };
		return pad;
	}

	// The folder of a game, with some of the files that the emulators look for. Gives the path of the game.
	fs::path randomGame()
	{
		const fs::path folder = root / "roms" / pick({ "Doom.pc", "Monkey Island", "\xff bad", "a.b" });
		fs::remove_all(folder);
		fs::create_directories(folder);
		for (const char* name : { "dosbox.cfg", "DOSBOX.CONF", "Dosbox.bat", "other.txt" })
			if (oneIn(3))
				write(folder / name, "x");
		if (oneIn(8))
			fs::create_directories(folder / "dosbox.conf");   // not a file

		const fs::path game = folder / pick({ "monkey.scummvm", "Monkey.scummvm", "a.b.scummvm", ".scummvm", "game.a26" });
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
		ctx.paths.screenshots = oneIn(4) ? fs::path() : root / "shots" / "";
		ctx.paths.emulatorConfigs = root / "configs";
		if (oneIn(2))
			ctx.installedEmulators[emulator] = randomInstalled(emulator);
		ctx.installedEmulators["other"] = { "/bin/true" };
		ctx.screenWidth = oneIn(3) ? 0 : 1920;
		ctx.screenHeight = oneIn(3) ? 0 : 1080;
		return ctx;
	}

	// Puts back what the emulators find, so that both codes start from the same files
	void prepareFiles(const std::string& ini, bool hasResources, bool isBlocked)
	{
		for (const char* folder : { "configs", "saves", "bios" })
			fs::remove_all(root / folder);
		fs::create_directories(root / "bios");
		if (!ini.empty())
			write(root / "configs" / "scummvm" / "scummvm.ini", ini);
		if (hasResources)
			write(root / "configs" / "dosbox" / "DOSBox-Staging.conf", "x");
		if (isBlocked)
			write(root / "saves", "a file where a folder must be");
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
		return result + "\n" + read(root / "configs" / "scummvm" / "scummvm.ini") + (fs::is_directory(root / "bios" / "scummvm" / "extra") ? "extra" : "") + (fs::is_directory(root / "saves" / "scummvm") ? "saves" : "");
	}

	template <typename Generator>
	void compare(const std::string& emulator, size_t& started)
	{
		const LaunchContext ctx = randomLaunch(emulator);
		const std::string ini = pick({ "", "[scummvm]\ngui_browser_native=true\nother = 1\n", "[monkey]\npath=/a\n" });
		const bool hasResources = oneIn(2);
		const bool isBlocked = oneIn(10);
		setenv("PATH", (oneIn(8) ? root / "none" : root / "bin").c_str(), 1);

		prepareFiles(ini, hasResources, isBlocked);
		const std::string expected = describe(ctx, [](const LaunchContext& c)
		    { return Generator().configure(c); });
		prepareFiles(ini, hasResources, isBlocked);
		const std::string result = describe(ctx, [](const LaunchContext& c)
		    { return Launch(c).prepare(); });
		CHECK(result == expected, expected + "---- Rust:\n" + result);
		started += expected.starts_with('[') ? 1 : 0;
	}
}   // namespace

int main()
{
	std::string folder = (fs::temp_directory_path() / "es-launch-parity-XXXXXX").string();
	if (mkdtemp(folder.data()) == nullptr)
		return 1;
	root = folder;
	fs::current_path(root);
	for (const char* name : { "stella", "scummvm", "flatpak" })
		write(root / "bin" / name, "#!/bin/sh\n", true);
	write(root / "bin" / "dosbox-staging", "not a program");
	write(root / "bin" / "dosbox", "#!/bin/sh\n", true);
	for (const char* name : { "stella", "scummvm", "dosbox_staging" })
		write(root / "installed" / name, "#!/bin/sh\n", true);

	size_t started = 0;
	for (int i = 0; i < 2000; ++i)
	{
		compare<reference::StellaGenerator>("stella", started);
		compare<reference::DosboxStagingGenerator>("dosbox_staging", started);
		compare<reference::ScummVMGenerator>("scummvm", started);
	}
	CHECK(started > 4000, std::to_string(started) + " games started");

	fs::current_path("/");
	fs::remove_all(root);
	std::printf("%zu games started\n", started);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
