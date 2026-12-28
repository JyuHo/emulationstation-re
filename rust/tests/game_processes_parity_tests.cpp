// Finds the programs of the same games with the Rust code and with the C++ code that it replaced
// (reference/OldGameProcesses.h), in a folder like /proc made for the test, then compares. Built with -DES_TESTS=ON, run
// with ctest.

#include "es_rust_game_processes.h"
#include "reference/OldGameProcesses.h"
#include "utils/RustText.h"

#include <unistd.h>

#include <cstdio>
#include <random>

namespace
{
	using Utils::RustText::view;

	std::mt19937_64 generator(20261237);   // always the same data, so a failure can be reproduced
	size_t failures = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	void check(bool isSame, const char* what)
	{
		if (!isSame && ++failures <= 10)
			printf("%s: not the same\n", what);
	}

	void addId(void* out, int32_t id) noexcept
	{
		static_cast<std::vector<pid_t>*>(out)->push_back(id);
	}

	void write(const std::string& file, const std::string& text)
	{
		std::ofstream(file, std::ios::binary) << text;
	}

	std::vector<pid_t> newPrograms()
	{
		std::filesystem::remove_all(OldGameProcesses::proc);
		std::filesystem::create_directories(OldGameProcesses::proc + "/self");
		std::vector<pid_t> ids = { 1 };
		for (size_t count = below(12); count > 0; count--)
		{
			const pid_t id = static_cast<pid_t>(2 + below(300));
			const std::string folder = OldGameProcesses::proc + "/" + std::to_string(id);
			if (!std::filesystem::create_directories(folder))
				continue;
			// A program can end while it is read
			if (below(10) != 0)
				write(folder + "/status", "Name:\tx\nState:\t" + pick({ "S (sleeping)", "R (running)", "Z (zombie)", "T (stopped)" }) + "\nTgid:\t1\nPPid:\t" + std::to_string(ids[below(ids.size())]) + "\nUid:\t1\n");
			if (below(10) != 0)
				write(folder + "/comm", pick({ "sh", "bash", "head", "cat", "retroarch", "AppRun", "Web Content", "tee", "sleeper", "pcsx2-qt", "" }) + "\n");
			write(folder + "/cmdline", pick({ "sh", "/usr/bin/x", "" }) + std::string(1, '\0') + pick({ "/roms/a.zip", "/roms/a.zip.bak", "/roms/b", "" }) + std::string(1, '\0'));
			write(folder + "/environ", "HOME=/home/me" + std::string(1, '\0') + pick({ "ES_RE_LAUNCH_ID=12-3", "ES_RE_LAUNCH_ID=12-34", "ES_RE_LAUNCH_ID=", "X=12-3" }) + std::string(1, '\0'));
			if (below(4) != 0)
				std::filesystem::create_symlink(pick({ "/usr/bin/retroarch", "/opt/ES.AppImage", "/tmp/.mount/AppRun", "/opt/x.AppImage (deleted)", "/AppRun/x" }), folder + "/exe");
			ids.push_back(id);
		}
		return ids;
	}

	void compare()
	{
		const auto ids = newPrograms();
		const EsText proc = view(OldGameProcesses::proc);
		const pid_t root = ids[below(ids.size())];

		std::vector<pid_t> tree;
		es_process_tree(proc, root, &tree, addId);
		check(tree == OldGameProcesses::processTree(root), "tree");

		OldGameProcesses::own = ids[below(ids.size())];
		const std::string command = pick({ "", "/roms/a.zip", "/roms/b", "none" });
		const std::string launch = pick({ "", "12-3", "12-34", "9" });
		std::vector<pid_t> found;
		es_processes_matching(proc, OldGameProcesses::own, view(command), view(launch), &found, addId);
		std::vector<pid_t> old;
		OldGameProcesses::addMatchingProcesses(old, command, launch);
		check(found == old, "matching");

		std::vector<pid_t> game;
		es_processes_of_game(proc, { ids.data(), ids.size() }, &game, addId);
		check(game == OldGameProcesses::gameProcesses(ids), "game");

		for (const pid_t id : ids)
		{
			check(es_process_is_running(proc, id) == OldGameProcesses::isProcessRunning(id), "running");
			std::string name;
			es_process_name(proc, id, &name, Utils::RustText::append);
			check(name == OldGameProcesses::processName(id), "name");
		}
	}
}   // namespace

int main()
{
	OldGameProcesses::proc = (std::filesystem::temp_directory_path() / ("es-game-processes-" + std::to_string(getpid()))).string();
	for (int i = 0; i < 3000; i++)
		compare();
	std::filesystem::remove_all(OldGameProcesses::proc);

	printf("3000 games, %zu different\n", failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
