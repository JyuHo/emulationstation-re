// Plays the same story with a made-up catalog of emulators: what it offers changes, emulators and cores are installed,
// updated and removed, and some files are damaged or dangerous. It is built twice, with the catalog of v4.0.0
// (reference/catalog-v4.0.0), from before its port to Rust, and with the one of ES. scenario_parity_tests.cpp runs both
// and compares what they did.

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "catalog/CatalogInstaller.h"
#include "services/httplib.h"
#include "story_requests.h"
#include "utils/Sha256.h"

#include <array>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <map>
#include <optional>
#include <random>
#include <regex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

// Those of main.cpp, which is not in this program
std::string gPlayVideo;
int gPlayVideoDuration = 0;
bool gRenderDemo = false;
std::string gRenderDemoCapture;
bool enable_startup_game = true;

namespace
{
	using Files = std::vector<std::pair<std::string, std::string>>;   // names and contents

	std::ofstream report;
	std::mt19937_64 generator;
	fs::path home;

	void say(const std::string& text)
	{
		report << text << "\n";
		report.flush();
	}

	size_t below(size_t count)
	{
		return static_cast<size_t>(generator() % count);
	}

	bool oneIn(size_t count)
	{
		return below(count) == 0;
	}

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[below(list.size())];
	}

	std::string readFile(const fs::path& path)
	{
		std::ifstream stream(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(stream), {} };
	}

	void writeFile(const fs::path& path, const std::string& content)
	{
		std::error_code error;
		fs::create_directories(path.parent_path(), error);
		std::ofstream(path, std::ios::binary) << content;
	}

	void writeProgram(const fs::path& path, const std::string& content)
	{
		writeFile(path, content);
		fs::permissions(path, fs::perms::owner_all);
	}

	uint32_t crcOf(const std::string& content)
	{
		uint32_t crc = ~0U;
		for (const char byte : content)
		{
			crc ^= static_cast<uint8_t>(byte);
			for (int bit = 0; bit < 8; ++bit)
				crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xEDB88320U : 0);
		}
		return ~crc;
	}

	// An archive without compression
	std::string zip(const Files& files)
	{
		const auto number = [](size_t value, int size)
		{
			std::string bytes;
			for (int i = 0; i < size; ++i)
				bytes += static_cast<char>(value >> (8 * i));
			return bytes;
		};
		std::string archive;
		std::string directory;
		for (const auto& [name, content] : files)
		{
			// version, flags, method, hour, day, sum, sizes, size of the name, nothing more
			const std::string entry = number(20, 2) + number(0, 4) + number(0, 2) + number(0x21, 2) + number(crcOf(content), 4) + number(content.size(), 4) + number(content.size(), 4) + number(name.size(), 2) + number(0, 2);
			directory += "PK\x01\x02" + number(20, 2) + entry + number(0, 10) + number(archive.size(), 4) + name;
			archive += "PK\x03\x04" + entry + name + content;
		}
		return archive + directory + "PK\x05\x06" + number(0, 4) + number(files.size(), 2) + number(files.size(), 2) + number(directory.size(), 4) + number(archive.size(), 4) + number(0, 2);
	}

	std::string tar(const Files& files)
	{
		const fs::path folder = home / "tar";
		for (const auto& [name, content] : files)
			if (!name.ends_with('/') && name.find("..") == std::string::npos && name[0] != '/')
				writeProgram(folder / name, content);
		const fs::path file = home / "made.tar.gz";
		const std::string command = "/usr/bin/tar --sort=name --mtime=@1700000000 --owner=0 --group=0 -czf '" + file.string() + "' -C '" + folder.string() + "' .";
		std::string content;
		if (std::system(command.c_str()) == 0)
			content = readFile(file);
		fs::remove_all(folder);
		fs::remove(file);
		return content;
	}

	// What the sites have: the address without "https://", and the file
	std::map<std::string, std::string> pages;
	std::map<std::string, int> errors;   // the pages that have a status of their own

	// Gives a page to a site, and its checksum
	std::string publish(const std::string& address, const std::string& content)
	{
		pages[address] = content;
		errors.erase(address);
		if (oneIn(14))
			errors[address] = oneIn(2) ? 404 : 500;
		const fs::path file = home / "sum";
		writeFile(file, content);
		std::string sum = Utils::Sha256::ofFile(file.string());
		fs::remove(file);
		if (oneIn(5))
			for (char& letter : sum)
				letter = static_cast<char>(std::toupper(letter));
		if (oneIn(12))
			sum[3] = sum[3] == '0' ? '1' : '0';   // a damaged file
		return sum;
	}

	std::string quoted(const std::string& text)
	{
		std::string json = "\"";
		for (const char letter : text)
			json += letter == '"' || letter == '\\' ? std::string("\\") + letter : std::string(1, letter);
		return json + "\"";
	}

	struct Known
	{
		const char* id;
		const char* name;
		const char* systems;
	};
	const std::array<Known, 7> EMULATORS = { {
		{ "pcsx2", "PCSX2", R"(["ps2"])" },
		{ "dolphin", "Dolphin", R"(["gamecube", "wii"])" },
		{ "duckstation", "Duck Station", R"(["psx"])" },
		{ "retroarch", "RetroArch", R"(["snes", "psx", "mystery"])" },
		{ "eden", "Eden \"Switch\"", R"(["switch"])" },
		{ "../evil", "Evil", R"(["psx"])" },
		{ "bare", "Bare", "[]" },
	} };
	const std::array<Known, 4> CORES = { {
		{ "snes9x", "Snes9x", R"(["snes"])" },
		{ "pcsx_rearmed", "PCSX ReARMed", R"(["psx"])" },
		{ "mgba", "mGBA", "[]" },
		{ "no/core", "Bad core", "[]" },
	} };

	std::string version()
	{
		return pick({ "1.0", "1.1", "v2.8.2", "2026-09-01", "" });
	}

	std::string appImage(const std::string& id)
	{
		const std::string version = ::version();
		const std::string address = "files.example/" + id + "/" + id + "-" + version + pick({ ".AppImage", ".AppImage?raw=1", "" });
		const std::string sum = publish(address, "\x7f"
		                                         "ELF " +
		        id + " " + version + std::string(below(3000), 'x'));
		return R"({ "type": "appimage", "url": )" + quoted("https://" + address) + R"(, "version": )" + quoted(version) + R"(, "sha256": )" + quoted(sum) + R"(, "size": 100 })";
	}

	std::string archive(const std::string& id)
	{
		const std::string version = ::version();
		const std::string inside = pick({ "", "bin/", "My Program-1.0/" });
		Files files = { { inside + id + ".AppImage", "program " + id + version }, { inside + "data/readme.txt", "read me " + version }, { inside + id + ".png", "picture" } };
		if (oneIn(3))
			files.insert(files.begin(), { inside + "data/", "" });
		if (oneIn(4))
			files.push_back({ inside + "portable/old.ini", "from the archive" });
		if (oneIn(4))
			files.push_back({ "../escaped.txt", "out" });
		if (oneIn(5))
			files.push_back({ "/absolute.txt", "out" });
		if (oneIn(8))
			files.erase(files.begin());

		const bool isZip = oneIn(2);
		std::string content = isZip ? zip(files) : tar(files);
		if (oneIn(12))
			content = content.substr(0, content.size() / 2);
		const std::string address = "files.example/" + id + "/" + version + (isZip ? pick({ ".zip", ".ZIP" }) : ".tar.gz");
		const std::string sum = publish(address, content);
		const std::string pattern = pick({ R"(\.AppImage$)", R"(\.AppImage$)", R"([^/]*\.AppImage$)", R"(^bin/.*\.AppImage$)", "(", "nothing" });
		const std::string mark = pick({ "", "", "portable/", "portable.txt", "../outside", "data/portable.ini" });
		return R"({ "type": "archive", "url": )" + quoted("https://" + address) + R"(, "version": )" + quoted(version) + R"(, "sha256": )" + quoted(sum) + R"(, "exec": )" + quoted(pattern) + (mark.empty() ? "" : R"(, "portable": )" + quoted(mark)) + " }";
	}

	std::string flatpak(const std::string& id)
	{
		const std::string name = "org.example." + id + pick({ "", "", ".Broken" });
		return R"({ "type": "flatpak", "ref": )" + quoted(name) + (oneIn(3) ? R"(, "remote": "other")" : "") + " }";
	}

	std::string builds(const std::string& id)
	{
		std::vector<std::string> list;
		for (size_t count = 1 + below(2); count > 0; --count)
		{
			const size_t kind = below(5);
			list.push_back(kind < 2 ? archive(id) : kind < 4 ? appImage(id)
			                                                 : flatpak(id));
		}
		std::string json;
		for (const std::string& build : list)
			json += (json.empty() ? "" : ", ") + build;
		return R"({ )" + quoted(catalog::hostArchitecture()) + ": [ " + json + " ] }";
	}

	// The catalog of this moment, and the files that it names
	void writeCatalog()
	{
		std::string emulators;
		for (const Known& emulator : EMULATORS)
			if (!oneIn(6))
				emulators += std::string(emulators.empty() ? "" : ",\n") + R"({ "id": )" + quoted(emulator.id) + R"(, "name": )" + quoted(emulator.name) + R"(, "systems": )" + emulator.systems + R"(, "binaries": [")" + (oneIn(4) ? "on-this-computer" : "not-here") + R"("], "logo": )" + quoted(pick({ "logos/one.png", "https://files.example/logo.svg", "" })) + R"(, "builds": )" + builds(emulator.id) + " }";

		std::string cores;
		for (const Known& core : CORES)
		{
			if (oneIn(6))
				continue;
			const std::string version = ::version();
			const std::string library = std::string(core.id) + "_libretro.so";
			Files files = { { oneIn(8) ? "other.so" : library, "core " + version }, { "readme.txt", "not kept" }, { "folder/" + library, "not this one" } };
			const std::string address = "cores.example/" + version + "/" + std::to_string(below(3)) + ".zip";
			publish(address, oneIn(10) ? "not an archive" : zip(files));
			cores += std::string(cores.empty() ? "" : ",\n") + R"({ "id": )" + quoted(core.id) + R"(, "name": )" + quoted(core.name) + R"(, "systems": )" + core.systems + R"(, "builds": { )" + quoted(catalog::hostArchitecture()) + R"(: { "url": )" + quoted("https://" + address) + R"(, "version": )" + quoted(version) + " } } }";
		}
		publish("cores.example/info.zip", zip({ { "snes9x_libretro.info", "about snes9x" }, { "mgba_libretro.info", "about mgba" }, { "sub/other.info", "no" }, { "license.txt", "no" } }));

		std::string json = R"({ "format": )" + pick({ "1", "1", "1", "1", "1", "1", "1", "1", "2" }) + R"(, "standalone": [ )" + emulators + R"( ], "cores": { "items": [ )" + cores + " ]" + (oneIn(4) ? "" : R"(, "info": "https://cores.example/info.zip")") + " } }";
		if (oneIn(12))
			json.resize(json.size() / 2);
		publish("raw.githubusercontent.com/JyuHo/es-re-catalog/main/catalog.json", json);
		publish("mine.example/catalog.json", json);
	}

	// A player can have its own programs, and its own version of some of them
	void writeTools()
	{
		for (const char* tool : { "sh", "tar", "gzip", "mkdir", "rm", "env" })
			fs::create_symlink(fs::path("/usr/bin") / tool, home / "bin" / tool);
		writeProgram(home / "bin/on-this-computer", "#!/bin/sh\n");
		if (!oneIn(3))
			writeProgram(home / "bin/flatpak", R"(#!/bin/sh
echo "flatpak $*" >> "$HOME/flatpak.txt"
for last; do :; done
case "$1" in remote-add) echo "a warning" >&2; exit 0;; esac
echo "Looking for $last"
printf '10%%\r  50%% \r\n\n100%%\n'
case "$last" in *Broken) echo "error: it does not work"; exit 3;; esac
case "$1" in
	install) mkdir -p "$XDG_DATA_HOME/flatpak/app/$last";;
	uninstall) rm -r "$XDG_DATA_HOME/flatpak/app/$last";;
esac
)");
		// Nothing of this computer can be started
		setenv("PATH", (home / "bin").c_str(), 1);
	}

	void writeSystems()
	{
		const std::string system = R"(<system><name>psx</name><fullname>PlayStation</fullname><path>)" + Paths::getRomsPath() + R"(/psx</path><extension>.cue .chd</extension><command>emulatorlauncher %ROM%</command><platform>psx</platform><theme>psx</theme><emulators><emulator name="libretro"><cores><core>pcsx_rearmed</core></cores></emulator></emulators></system>)";
		writeFile(fs::path(Paths::getConfigPath()) / "es_systems.cfg", "<?xml version=\"1.0\"?>\n<systemList>" + system + "</systemList>\n");
		if (oneIn(3))
			writeFile(fs::path(Paths::getConfigPath()) / "es_systems_snes.cfg", "<?xml version=\"1.0\"?>\n<systemList><system><name>snes</name><fullname>Mine</fullname><path>/games/snes</path><extension>.sfc</extension></system></systemList>\n");
	}

	class Server
	{
	  public:
		bool start(int port)
		{
			mServer.Get(".*", [](const httplib::Request& request, httplib::Response& answer)
			    {
				    // /times/address
				    const std::string address = request.target.substr(request.target.find('/', 1) + 1);
				    const auto page = pages.find(address);
				    const auto error = errors.find(address);
				    answer.status = error != errors.end() ? error->second : page != pages.end() ? 200 : 404;
				    answer.set_content(answer.status == 200 ? page->second : "no such file", "application/octet-stream"); });
			if (!mServer.bind_to_port("127.0.0.1", port))
				return false;
			std::thread([this]
			    { mServer.listen_after_bind(); })
			    .detach();   // it runs until the end
			while (!mServer.is_running())
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			return true;
		}

	  private:
		httplib::Server mServer;
	};

	// The percents depend on the speed of the computer
	std::string withoutPercent(const std::string& text)
	{
		return std::regex_replace(text, std::regex("( *[:>(-]* *\\d+ ?%\\)?)$"), "");
	}

	struct Steps
	{
		std::string last;
		void operator()(const std::string& text)
		{
			const std::string shown = text.starts_with("D") || text.starts_with("T") ? withoutPercent(text) : text;   // "Downloading"
			if (shown != last)
				say("  shows " + shown);
			last = shown;
		}
	};

	void tell(const std::string& step, const CatalogInstaller::Result& result)
	{
		say(step + " gives " + std::to_string(result.second) + " " + result.first);
		for (const std::string& request : StoryRequests::all().take())
			say("  request " + request);
	}

	// Without a checksum in the lines: the files are compared
	void describe(const catalog::Installed& installed)
	{
		for (const auto* items : { &installed.emulators, &installed.cores })
			for (const auto& [id, item] : *items)
			{
				std::string line = "  has " + id + "|" + item.type + "|" + item.version + "|" + item.path + "|" + item.ref;
				for (const std::string& part : item.command)
					line += "|" + part;
				say(line);
			}
	}

	std::optional<catalog::Catalog> shown;

	// As the page of the catalog does when it opens
	void look()
	{
		const std::string address = pick({ "", "", "https://mine.example/catalog.json", "https://nowhere.example/catalog.json" });
		SystemConf::getInstance()->set("global.catalog.url", address);
		std::string error = "-";
		shown = CatalogInstaller::fetchCatalog(&error);
		tell("catalog " + address + (shown ? " read" : " refused"), { error, 0 });
		const catalog::Installed installed = CatalogInstaller::loadInstalled();
		describe(installed);
		if (!shown)
			return;
		for (const catalog::Emulator& emulator : shown->emulators)
		{
			const catalog::Build* build = catalog::preferredBuild(emulator, CatalogInstaller::isFlatpakAvailable());
			say("  emulator " + emulator.id + "|" + emulator.name + "|" + emulator.logo + "|" + std::to_string(emulator.builds.size()) + "|" + (build != nullptr ? catalog::typeName(build->type) + " " + build->version : "none") + "|" + std::to_string(static_cast<int>(CatalogInstaller::state(emulator, installed))) + (CatalogInstaller::hasOwnFiles(emulator.id) ? "|own files" : "") + (CatalogInstaller::lacksVisualCpp(emulator.id) ? "|lacks" : ""));
		}
		for (const catalog::Core& core : shown->cores)
			say("  core " + core.id + "|" + core.name + "|" + core.version + "|" + std::to_string(static_cast<int>(CatalogInstaller::state(core, installed))));
	}

	void installEmulator()
	{
		const std::string id = EMULATORS[below(EMULATORS.size())].id;
		tell("install " + id, CatalogInstaller::installEmulator(id, Steps{}));
	}

	// Often one that is installed
	template <typename List>
	std::string toRemove(const std::map<std::string, catalog::InstalledItem>& installed, const List& list)
	{
		if (installed.empty() || oneIn(6))
			return list[below(list.size())].id;
		return std::next(installed.cbegin(), static_cast<long>(below(installed.size())))->first;
	}

	void removeEmulator()
	{
		const std::string id = toRemove(CatalogInstaller::loadInstalled().emulators, EMULATORS);
		const bool keeps = oneIn(2);
		tell((keeps ? "remove but own files " : "remove ") + id, CatalogInstaller::uninstallEmulator(id, keeps, Steps{}));
	}

	void installCore()
	{
		const std::string id = CORES[below(CORES.size())].id;
		tell("install core " + id, CatalogInstaller::installCore(id, Steps{}));
	}

	void removeCore()
	{
		const std::string id = toRemove(CatalogInstaller::loadInstalled().cores, CORES);
		tell("remove core " + id, CatalogInstaller::uninstallCore(id, Steps{}));
	}

	// What an emulator leaves in its folder
	void playWithEmulator()
	{
		for (const Known& emulator : EMULATORS)
		{
			const fs::path folder = fs::path(Paths::getEmulatorsPath()) / emulator.id;
			if (emulator.id[0] == '.' || (!fs::exists(folder) && !oneIn(6)) || oneIn(3))
				continue;
			writeFile(folder / pick({ "portable/save.dat", "portable/old.ini", "saves/one.sav", "portable.txt" }), "mine " + std::to_string(below(100)));
			say(std::string("played with ") + emulator.id);
		}
	}

	std::string installedFile()
	{
		return Paths::getEmulatorsPath() + "/installed.json";
	}

	// ES was in another folder when it installed the emulators
	void move()
	{
		const std::string now = Paths::getEmulatorsPath();
		std::vector<fs::path> files = { installedFile() };
		for (const auto& entry : fs::directory_iterator(Paths::getConfigPath()))
			if (entry.path().filename().string().starts_with("es_systems_"))
				files.push_back(entry.path());
		for (const fs::path& file : files)
		{
			std::string content = readFile(file);
			for (size_t at = content.find(now); at != std::string::npos; at = content.find(now, at + 1))
				content.replace(at, now.size(), "/old place/emulators");
			if (!content.empty())
				writeFile(file, content);
		}
		say("moved");
		CatalogInstaller::followMovedFolder();
		describe(CatalogInstaller::loadInstalled());
	}

	void damageInstalled()
	{
		writeFile(installedFile(), pick({ "", "{", "[]", R"({ "emulators": { "pcsx2": { "type": "appimage" } } })" }));
		say("damaged");
		describe(CatalogInstaller::loadInstalled());
	}

	// Which files can be started, and what is left anywhere
	void describeFiles()
	{
		std::set<std::string> lines;
		for (const auto& entry : fs::recursive_directory_iterator(home))
		{
			const bool canStart = (entry.status().permissions() & fs::perms::owner_exec) != fs::perms::none;
			lines.insert(fs::relative(entry.path(), home).string() + (entry.is_directory() ? "/" : canStart ? " starts"
			                                                                                                : ""));
		}
		for (const std::string& line : lines)
			say("left " + line);
	}
}   // namespace

// catalog_scenario <folder> <number of the story> <port of the sites>
int main(int argc, char* argv[])
{
	if (argc != 4)
		return 2;
	std::signal(SIGPIPE, SIG_IGN);
	home = argv[1];
	generator.seed(std::strtoull(argv[2], nullptr, 10));
	StoryRequests::all().server = std::string("http://127.0.0.1:") + argv[3];
	report.open(home / "report.txt");

	Paths::createUserDirectories();
	Settings::getInstance()->setString("LogLevel", "debug");
	Log::init();
	writeSystems();
	writeTools();
	Server server;
	if (!server.start(std::atoi(argv[3])))
		return 3;

	using Action = void (*)();
	const std::vector<Action> actions = { installEmulator, installEmulator, installEmulator, installEmulator, installCore, installCore, removeEmulator, removeEmulator, removeCore, playWithEmulator, look, writeCatalog, move };
	writeCatalog();
	for (int step = 0; step < 40; ++step)
	{
		if (step % 8 == 0)
			look();
		actions[below(actions.size())]();
		if (oneIn(40))
			damageInstalled();
	}
	look();
	describeFiles();
	Log::close();
	report.close();
	std::_Exit(0);   // the server still runs
}
