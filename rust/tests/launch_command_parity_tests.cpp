// Builds the command of the same games with the Rust code and with the C++ code that it replaced
// (reference/OldLaunchCommand.h), then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_launch_command.h"
#include "reference/OldLaunchCommand.h"
#include "utils/RustText.h"

#include <cstdio>
#include <cstdlib>
#include <random>

namespace
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	std::mt19937_64 generator(20261236);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	void check(bool isSame, const char* what, const std::string& of)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: %s\n", what, of.c_str());
	}

	void compareCommands()
	{
		// The values have no word like %ROM%: the C++ code replaced them again, inside the quotes of a name too
		static const std::vector<std::string> WORDS = { "%SYSTEM%", "%ROM%", "%BASENAME%", "%ROM_RAW%", "%EMULATOR%", "%CORE%", "%HOME%", "%GAMENAME%", "%SYSTEMNAME%",
			"%GAMEINFOXML%", "%CONTROLLERSCONFIG%", "%NETPLAY%", "emulatorlauncher", "-system", "-emulator", "-core", "%", "%%", "100%", "%other%", "%rom%", "\"a b\"", "&&", "é" };
		static const std::vector<std::string> VALUES = { "", "snes", "It's a game", "a;b $(x) `y`", "/roms/a\\ b.zip", "50% off", "ドラゴン", "''", "a\nb" };

		std::string command = "x";
		for (size_t count = below(10); count > 0; count--)
			command += pick({ " ", " ", " ", "" }) + pick(WORDS);

		const OldLaunchCommand::Launch old = { command, pick(VALUES), pick(VALUES), pick(VALUES), pick(VALUES), below(3) == 0, pick(VALUES), pick(VALUES), pick(VALUES), pick(VALUES),
			pick(VALUES), pick(VALUES), below(4) != 0, below(2) == 0, static_cast<int>(below(4)) - 1, static_cast<int>(below(4)), static_cast<int>(below(65536)), pick(VALUES), pick(VALUES), pick(VALUES) };
		const EsText controllers = view(old.controllersConfig);
		const EsLaunchCommand launch = { view(old.command), view(old.systemName), view(old.systemFullName), view(old.emulator), view(old.core), old.forceCore, view(old.rom), view(old.rom_raw),
			view(old.basename), view(old.gameName), view(old.fileInfo), old.includeControllers ? &controllers : nullptr, old.isNetplaySupported, old.monitorId, old.netPlayMode, old.port,
			view(old.ip), view(old.session), view(old.netplayClientPassword) };
		std::string made;
		es_launch_command(&launch, &made, append);
		check(made == OldLaunchCommand::command(old), "command", command + "\n  " + made + "\n  " + OldLaunchCommand::command(old));
	}

	void compareEnds()
	{
		const std::string times = pick({ "", "0", "12", "x", "7 times", "-3" });
		const std::string seconds = pick({ "", "0", "3600", "2000000000", "abc" });
		const int64_t session = static_cast<int64_t>(below(30)) * (below(4) == 0 ? 1000 : 1);
		int64_t total = 0;
		const std::string newTimes = std::to_string(es_game_played(view(times), view(seconds), session, &total));
		check(std::pair(newTimes, total < 0 ? seconds : std::to_string(total)) == OldLaunchCommand::played(times, seconds, session), "played", times + " " + seconds);

		std::vector<OldLaunchCommand::SaveState> states;
		for (size_t count = below(5); count > 0; count--)
			states.push_back({ pick({ "a", "b", "c" }), static_cast<int64_t>(below(5)), static_cast<int>(below(5)) - 1 });
		std::vector<EsChosenState> found;
		for (const auto& state : states)
			found.push_back({ view(state.fileName), state.creationDate, state.slot });
		const std::string file = pick({ "a", "b", "c", "d" });
		const EsChosenState chosen = { view(file), static_cast<int64_t>(below(6)), static_cast<int32_t>(below(6)) - 1 };
		check(es_state_find_again({ found.data(), found.size() }, &chosen) == OldLaunchCommand::restartPlace(states, file, chosen.date, chosen.slot), "state", file);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; i++)
	{
		compareCommands();
		compareEnds();
	}

	printf("200000 commands, 200000 ends of a game, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
