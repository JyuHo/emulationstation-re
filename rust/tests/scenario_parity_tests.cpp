// Plays the stories of romm_scenario.cpp, scraper_scenario.cpp, catalog_scenario.cpp or online_scenario.cpp with the code of
// v4.0.0 and with the one of ES, and compares the requests that the server got, what ES showed and the files it left. The
// library of library_scenario.cpp is everywhere in ES: what it wrote with v4.0.0 is kept in files. Built with -DES_TESTS=ON,
// run with ctest.

#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <netinet/in.h>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include <zlib.h>

namespace fs = std::filesystem;

namespace
{
	std::string content(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return { std::istreambuf_iterator<char>(stream), {} };
	}

	// A port that is free now
	int freePort()
	{
		const int handle = socket(AF_INET, SOCK_STREAM, 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		socklen_t size = sizeof(address);
		const bool isBound = bind(handle, reinterpret_cast<sockaddr*>(&address), size) == 0 && getsockname(handle, reinterpret_cast<sockaddr*>(&address), &size) == 0;
		close(handle);
		return isBound ? ntohs(address.sin_port) : 0;
	}

	int run(const std::string& program, const fs::path& folder, int story, int port)
	{
		const pid_t child = fork();
		if (child == 0)
		{
			setenv("HOME", folder.c_str(), 1);
			for (const char* name : { "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME", "XDG_RUNTIME_DIR" })
				setenv(name, (folder / name).c_str(), 1);
			setenv("XDG_CONFIG_DIRS", (folder / "etc").c_str(), 1);
			setenv("XDG_DATA_DIRS", (folder / "share").c_str(), 1);
			setenv("TZ", "UTC", 1);
			setenv("SDL_AUDIO_DRIVER", "dummy", 1);       // the one of PipeWire can block when nothing answers in XDG_RUNTIME_DIR
			setenv("ALSA_CONFIG_PATH", "/dev/null", 1);   // neither must the volume go to PipeWire
			setenv("PATH", (folder / "bin:/usr/bin:/bin").c_str(), 1);
			const std::string number = std::to_string(story);
			const std::string address = std::to_string(port);
			const bool isOpen = freopen((folder / "output.txt").c_str(), "w", stdout) != nullptr && freopen((folder / "errors.txt").c_str(), "w", stderr) != nullptr;
			alarm(300);   // a story that does not end is a failure
			if (isOpen)
				execl(program.c_str(), program.c_str(), folder.c_str(), number.c_str(), address.c_str(), nullptr);
			_exit(127);
		}
		int status = 0;
		return child > 0 && waitpid(child, &status, 0) == child ? status : -1;
	}

	// What changes at each run: the dates of today, and the identifiers that are random
	std::string masked(const std::string& text)
	{
		static const std::regex date(R"(20[2-9]\d[-/]?[01]\d[-/]?[0-3]\d[-T ]?[0-2]\d:?[0-5]\d(:?[0-5]\dZ?)?)");
		static const std::regex archive("1980-01-01[T ]00:00(:00Z?)?");   // v4.0.0 gave this date to the files of an archive
		static const std::regex device(R"([0-9a-f]{8}-?[0-9a-f]{4}-?[0-9a-f]{4}-?[0-9a-f]{4}-?[0-9a-f]{12})");
		static const std::regex seconds(R"(\b1(79|[89]\d)\d{7}\b)");   // since 1970, the ones of the story are before
		static const std::regex year("^20(2[6-9]|[3-9])");             // those of the story are before
		std::string result;
		auto last = text.cbegin();
		for (std::sregex_iterator it(text.cbegin(), text.cend(), date); it != std::sregex_iterator(); ++it)
		{
			result.append(last, text.cbegin() + it->position());
			const std::string found = it->str();
			result += std::regex_search(found, year) && found.rfind("2026-0", 0) != 0 && found.rfind("2026-1", 0) != 0 ? "<now>" : found;
			last = text.cbegin() + it->position() + it->length();
		}
		result.append(last, text.cend());
		return std::regex_replace(std::regex_replace(std::regex_replace(result, archive, "<now>"), device, "<device>"), seconds, "<now>");
	}

	// What the player saw has no order
	std::string sorted(const std::string& text)
	{
		std::multiset<std::string> lines;
		std::istringstream stream(text);
		for (std::string line; std::getline(stream, line);)
			lines.insert(line);
		std::string result;
		for (const std::string& line : lines)
			result += line + "\n";
		return result;
	}

	// The report and all the files, in an order that is always the same
	std::vector<std::string> describe(const fs::path& folder, const std::regex& logged)
	{
		std::vector<std::string> lines;
		std::ifstream report(folder / "report.txt");
		for (std::string line; std::getline(report, line);)
			lines.push_back(masked(line));
		std::set<std::string> files;   // the saves that are copied twice in the same second are there once
		for (const auto& entry : fs::recursive_directory_iterator(folder))
		{
			const std::string name = fs::relative(entry.path(), folder).string();
			if (entry.is_regular_file() && name != "report.txt" && name != "errors.txt" && name.find("es_log") == std::string::npos)
			{
				const std::string text = masked(content(entry.path()));
				files.insert("file " + masked(name) + "\n" + (entry.path().filename() == "viewed.txt" ? sorted(text) : text));
			}
		}
		lines.insert(lines.end(), files.cbegin(), files.cend());
		// Several threads write in the log. The space on the disk, the number of threads and the one of a game change, and
		// a damaged file is now told in other words
		static const std::regex space("limit \\d+ MB|, \\d+ in parallel|^(.*)\\[Thread \\d+\\]");
		std::multiset<std::string> messages;
		for (const auto& entry : fs::recursive_directory_iterator(folder))
			if (entry.path().filename() == "es_log.txt")
			{
				std::ifstream log(entry.path());
				for (std::string line; std::getline(log, line);)
				{
					std::smatch match;
					if (std::regex_search(line, match, logged) && line.find("unable to parse") == std::string::npos)
						messages.insert("log " + masked(std::regex_replace(line.substr(static_cast<size_t>(match.position())), space, "$1")));
				}
			}
		lines.insert(lines.end(), messages.cbegin(), messages.cend());
		return lines;
	}

	std::vector<std::string> maskedLines(std::istream& text)
	{
		std::vector<std::string> lines;
		for (std::string line; std::getline(text, line);)
			lines.push_back(masked(line));
		return lines;
	}

	// What a story wrote with v4.0.0, kept by rust/tests/record_library.sh
	std::vector<std::string> recorded(const fs::path& file)
	{
		std::stringstream text;
		if (const gzFile stream = gzopen(file.c_str(), "rb"); stream != nullptr)
		{
			char piece[4096];
			for (int size = 0; (size = gzread(stream, piece, sizeof(piece))) > 0;)
				text.write(piece, size);
			gzclose(stream);
		}
		return maskedLines(text);
	}

	bool compare(const std::vector<std::string>& before, const std::vector<std::string>& after, int story)
	{
		size_t differences = 0;
		for (size_t i = 0; i < before.size() || i < after.size(); ++i)
		{
			const std::string old = i < before.size() ? before[i] : "(nothing)";
			const std::string now = i < after.size() ? after[i] : "(nothing)";
			if (old == now || ++differences > 3)
				continue;
			// A file is a single item: only its first line that differs is interesting
			size_t start = 0;
			for (size_t at = 0; at < old.size() && at < now.size() && old[at] == now[at]; ++at)
				if (old[at] == '\n')
					start = at + 1;
			std::fprintf(stderr, "story %d, item %zu %s\n  before: %s\n  now:    %s\n", story, i + 1, start > 0 ? old.substr(0, old.find('\n')).c_str() : "", old.substr(start, old.find('\n', start) - start).c_str(), now.substr(start, now.find('\n', start) - start).c_str());
		}
		return differences == 0;
	}
}   // namespace

// scenario_parity_tests <program with the old code> <program with the new code> <messages of the log> [first] [count]
// The first one can also be the folder of what the old code wrote. Then only the reports are compared
int main(int argc, char* argv[])
{
	if (argc < 4)
		return 2;
	const std::regex logged(argv[3]);   // a message starts where it matches
	const int first = argc > 4 ? std::atoi(argv[4]) : 1;
	const int count = argc > 5 ? std::atoi(argv[5]) : 12;

	const bool isRecorded = fs::is_directory(argv[1]);
	const fs::path root = fs::temp_directory_path() / ("scenario-" + std::to_string(getpid()));
	// Lists of games have paths, and the size of another list: with a record the path always has the same size
	std::string home = root / "home";
	if (isRecorded && home.size() < 100)
		home.resize(100, '_');
	int failures = 0;
	size_t size = 0;
	for (int story = first; story < first + count; ++story)
	{
		const int port = freePort();
		std::vector<std::string> told[2];
		if (isRecorded)
			told[0] = recorded(fs::path(argv[1]) / ("story-" + std::to_string(story) + ".txt.gz"));
		for (int side = isRecorded ? 1 : 0; side < 2; ++side)
		{
			// The same folder: its path is in the files
			const fs::path folder = home;
			fs::remove_all(folder);
			fs::create_directories(folder / "XDG_RUNTIME_DIR");
			fs::create_directories(folder / "bin");
			std::ofstream(folder / "bin/batocera-systems") << "#!/bin/sh\necho \"called with $*\" >&2\ncat <<'END'\n> psx\nMISSING 0123456789abcdef0123456789abcdef bios/scph1001.bin\nMISSING - bios/SCPH1001.BIN\nUNTESTED - /userdata/bios/neogeo.zip\n> snes\nMISSING - ../escape.bin\nMISSING - bios/neogeo.zip\nEND\n";
			fs::permissions(folder / "bin/batocera-systems", fs::perms::owner_all);
			const int status = run(argv[1 + side], folder, story, port);
			if (status != 0)
			{
				std::fprintf(stderr, "story %d: the program with the %s code stopped (%d)\n%s\n", story, side == 0 ? "old" : "new", status, content(folder / "errors.txt").substr(0, 2000).c_str());
				++failures;
			}
			std::ifstream report(folder / "report.txt");
			told[side] = isRecorded ? maskedLines(report) : describe(folder, logged);
			if (std::getenv("KEEP_STORIES") != nullptr)
			{
				const fs::path kept = fs::path(std::getenv("KEEP_STORIES")) / std::to_string(story) / (side == 0 ? "before" : "now");
				fs::remove_all(kept);
				fs::create_directories(kept.parent_path());
				fs::copy(folder, kept, fs::copy_options::recursive);
			}
		}
		size += told[0].size();
		if (told[0].size() < 50 || !compare(told[0], told[1], story))
			++failures;
	}
	fs::remove_all(root);
	std::printf("%d stories, %zu lines, %d failures\n", count, size, failures);
	return failures == 0 ? 0 : 1;
}
