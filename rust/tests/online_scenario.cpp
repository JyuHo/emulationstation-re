// Plays the same story of a player online, with made-up servers: quick matches, matches with a friend, searches in the
// background, rankings, challenges, profile. It is built twice, with the code of v4.0.0 (reference/online-v4.0.0) and with
// the one of ES. scenario_parity_tests.cpp runs both and compares what they did.

#include "FileData.h"
#include "HttpReq.h"
#include "Log.h"
#include "MetaData.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "CollectionSystemManager.h"
#include "Window.h"
#include "challenges/Challenges.h"
#include "es_rust.h"
#include "es_rust_challenge_app.h"
#include "guis/GuiOnlineOpponent.h"
#include "guis/GuiVersusSearch.h"
#include "online/OnlineKey.h"
#include "online/OnlineNextKey.h"
#include "online/OnlineProfile.h"
#include "online/ServiceState.h"
#include "online_relay.h"
#include "online_site.h"
#include "story_clock.h"
#include "story_requests.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "versus/VersusAgreement.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"
#include "versus/VersusJoin.h"
#include "versus/VersusMeeting.h"
#include "versus/VersusNews.h"
#include "versus/VersusPlayers.h"
#include "versus/VersusProgram.h"
#include "versus/VersusQuickMatch.h"
#include "versus/VersusRanking.h"
#include "versus/VersusReferee.h"
#include "versus/VersusSearch.h"
#include "versus/VersusServer.h"
#include "versus/VersusWait.h"
#include "views/ViewController.h"

#include <algorithm>
#include <arpa/inet.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <dlfcn.h>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <mutex>
#include <netdb.h>
#include <netinet/in.h>
#include <random>
#include <regex>
#include <set>
#include <string>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using Utils::RustText::view;

// Those of main.cpp, which is not in this program
std::string gPlayVideo;
int gPlayVideoDuration = 0;
bool gRenderDemo = false;
std::string gRenderDemoCapture;
bool enable_startup_game = true;

namespace
{
	constexpr int RELAY_PORT = 55435;   // of RetroArch

	std::ofstream report;
	std::mt19937_64 generator;
	fs::path home;
	OnlineSite site;
	OnlineRelay relay;
	Window* window = nullptr;   // without a renderer
	std::string chosenServer;
	std::atomic<unsigned> farRelays{ 0 };   // those that do not answer, a bit for each one

	std::mutex showing;
	std::vector<std::string> shown;   // the messages on the screen

	// The ping changes at each run
	void say(const std::string& text)
	{
		static const std::regex ping(R"re("(madrid|nyc|saopaulo|singapore)":\d+)re");
		report << std::regex_replace(text, ping, "\"$1\":<ping>") << "\n";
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

	void rest(int milliseconds)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
	}

	// For what comes in another thread. False after a minute of the story
	bool waitFor(const std::function<bool()>& isTrue)
	{
		for (int turn = 0; turn < 6000; ++turn)
		{
			if (isTrue())
				return true;
			rest(10);
		}
		return false;
	}

	std::string hex(const std::string& bytes)
	{
		constexpr std::string_view digits = "0123456789abcdef";
		std::string text;
		for (const unsigned char byte : bytes)
			text.append({ digits[byte >> 4], digits[byte & 15] });
		return text;
	}

	// What this step did, and the servers forget it
	void finishStep()
	{
		for (const std::string& request : StoryRequests::all().take())
			say("  request " + request);
		for (const std::string& line : relay.take())
			say("  relay " + line);
		const std::scoped_lock lock(showing);
		for (const std::string& text : std::exchange(shown, {}))
			say("  shows " + text);
	}

	void startStep(const std::string& name)
	{
		finishStep();
		if (std::getenv("STEP_TIMES") != nullptr)
			std::fprintf(stderr, "@ %.1f %s\n", std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count() / StoryClock::SPEED, name.c_str());
		site.clear();
		relay.prepare({});
		farRelays = 0;
		say("step " + name);
	}
}   // namespace

// The messages of ES on the screen: this program is linked with --wrap
extern "C" void __wrap__ZN6Window26displayNotificationMessageERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEi(Window* /*window*/, const std::string& message, int duration)
{
	const std::scoped_lock lock(showing);
	shown.push_back(message + "|" + std::to_string(duration));
}

// The connection to the relay is not made by the thread of the requests: story_requests.h does not see it
extern "C" int curl_easy_perform(void* handle)
{
	static auto* const real = reinterpret_cast<int (*)(void*)>(dlsym(RTLD_NEXT, "curl_easy_perform"));
	StoryRequests::all().send(handle);
	return real(handle);
}

// The relays of RetroArch are on this computer, and only open connections
extern "C" int getaddrinfo(const char* name, const char* service, const addrinfo* hints, addrinfo** found)
{
	static auto* const real = reinterpret_cast<int (*)(const char*, const char*, const addrinfo*, addrinfo**)>(dlsym(RTLD_NEXT, "getaddrinfo"));
	constexpr std::array places = { "europe-west1", "us-east1", "southamerica-east1", "asia-southeast1" };
	for (size_t index = 0; name != nullptr && index < places.size(); ++index)
		if (std::string_view(name).starts_with(places[index]))
			return real(("127.0.1." + std::to_string(index + 1)).c_str(), service, hints, found);
	return real(name, service, hints, found);
}

extern "C" int connect(int handle, const sockaddr* address, socklen_t size)
{
	const auto* place = reinterpret_cast<const sockaddr_in*>(address);
	if (address->sa_family != AF_INET || ntohs(place->sin_port) != RELAY_PORT)
		return static_cast<int>(syscall(SYS_connect, handle, address, size));
	const unsigned index = (ntohl(place->sin_addr.s_addr) & 255) - 1;
	errno = ECONNREFUSED;
	return (farRelays & (1U << index)) != 0 ? -1 : 0;
}

// The keys of the players are not random: the first one is always the same, then the next one
extern "C" int open64(const char* path, int flags, ...)
{
	va_list values;
	va_start(values, flags);
	const auto mode = va_arg(values, mode_t);
	va_end(values);
	if (std::string_view(path) != "/dev/urandom")
		return static_cast<int>(syscall(SYS_openat, AT_FDCWD, path, flags | O_LARGEFILE, mode));
	static std::atomic<uint64_t> count{ 0 };
	std::mt19937_64 numbers(++count);
	std::string bytes;
	while (bytes.size() < 4096)
		bytes += static_cast<char>(numbers() % 256);
	const int handle = memfd_create("random", MFD_CLOEXEC);
	if (write(handle, bytes.data(), bytes.size()) < 0 || lseek(handle, 0, SEEK_SET) != 0)
		return -1;
	return handle;
}

namespace
{
	// ---- What the player has ----

	using Files = std::vector<std::pair<std::string, std::string>>;

	void writeFile(const fs::path& path, const std::string& content)
	{
		fs::create_directories(path.parent_path());
		std::ofstream(path, std::ios::binary) << content;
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

	std::string crcText(const std::string& content)
	{
		const uint32_t crc = crcOf(content);
		return hex({ static_cast<char>(crc >> 24), static_cast<char>(crc >> 16), static_cast<char>(crc >> 8), static_cast<char>(crc) });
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

	const Files DUEL = { { "duel.p1", "the program" }, { "duel.c1", "the pictures" }, { "duel.v1", "the voices" } };
	const Files MACHINE = { { "bios.rom", "the machine" } };
	const Files COOP = { { "coop.p1", "two against all" } };
	const Files NAOMI = { { "fight.pic", "a key" } };
	const std::string KART = "a cartridge of 32 letters, no more";

	std::string sums(const Files& files)
	{
		std::string text;
		for (const auto& [name, content] : files)
			text += (text.empty() ? "\"" : ", \"") + name + "\": \"" + crcText(content) + "\"";
		return "{" + text + "}";
	}

	// The same as the files of resources/versus
	void writeDefinitions()
	{
		const std::string memory = R"("wins": [{"space": "ram", "address": "10"}, {"space": "ram", "address": "11"}], "target": 2, "humans": [{"space": "ram", "address": "20", "value": 1}, {"space": "ram", "address": "21", "value": 1}])";
		const fs::path folder = fs::path(Paths::getDataPath()) / "resources/versus";
		const auto define = [&folder](const std::string& id, const std::string& content)
		{ writeFile(folder / (id + ".json"), R"({ "format": 1, "id": ")" + id + "\", " + content + " }"); };
		define("duel", R"("name": "The Duel", "genre": "fight", "system": "arcade", "core": "fbneo", "games": ["duel", "duelj"], "files": )" + sums(DUEL) + R"(, "bios": {"name": "machine", "files": )" + sums(MACHINE) + "}, " + memory);
		define("kart", R"("name": "Kart", "genre": "race", "system": "snes", "core": "snes9x", "games": ["Kart"], "cartridge": {"name": "Kart (Europe).sfc", "size": )" + std::to_string(KART.size()) + R"(, "crc": ")" + crcText(KART) + "\"}, " + memory);
		define("coop", R"("name": "All Together", "genre": "action", "mode": "coop", "system": "arcade", "core": "fbneo", "games": ["coop"], "files": )" + sums(COOP));
		define("naomi", R"("name": "Another Duel", "genre": "fight", "system": "naomi", "emulator": "flycast", "core": "flycast", "games": ["fight"], "files": )" + sums(NAOMI) + ", " + memory);
		define("absent", R"("name": "No Core", "genre": "fight", "system": "arcade", "core": "mame", "games": ["coop"], "files": )" + sums(COOP) + ", " + memory);
		define("wrong", R"("name": "")");
		writeFile(folder / "damaged.json", "{");
		writeFile(folder / "readme.txt", "not a game");
	}

	// Most of the time the right files, and sometimes others
	void writeGames()
	{
		const fs::path roms = home / "roms";
		Files duel = DUEL;
		if (oneIn(4))
			duel[below(3)].second += " of another version";
		if (!oneIn(8))
			writeFile(roms / "mame" / pick({ "duel.zip", "duel.zip", "duelj.zip" }), oneIn(10) ? "not an archive" : zip(duel));
		if (!oneIn(4))
			writeFile(fs::path(Paths::getBiosPath()) / "machine.zip", zip(MACHINE));
		writeFile(roms / "mame/coop.zip", zip(COOP));
		if (!oneIn(6))
			writeFile(roms / "snes" / pick({ "Kart.sfc", "another name.sfc" }), oneIn(6) ? KART + "!" : KART);
		writeFile(roms / "snes/Something.sfc", "something");
		writeFile(roms / "naomi/fight.zip", zip(NAOMI));
		const auto system = [&roms](const std::string& name, const std::string& platform, const std::string& extensions)
		{ return "<system><name>" + name + "</name><fullname>System " + name + "</fullname><path>" + (roms / name).string() + "</path><extension>" + extensions + "</extension><command>true</command><platform>" + platform + "</platform><theme>" + name + "</theme></system>\n"; };
		writeFile(fs::path(Paths::getConfigPath()) / "es_systems.cfg", "<?xml version=\"1.0\"?>\n<systemList>\n" + system("mame", "arcade", ".zip") + system("snes", "snes", ".sfc .zip") + system("naomi", "naomi", ".zip") + "</systemList>\n");
	}

	void writePrograms()
	{
		const fs::path cores = Paths::getCoresPath();
		writeFile(cores / "fbneo_libretro.so", "the core of fbneo");
		if (!oneIn(8))
			writeFile(cores / "snes9x_libretro.so", "the core of snes9x");
		if (oneIn(8))
			return;
		const fs::path flycast = home / "bin/flycast";
		writeFile(flycast, "#!/bin/sh\n");
		fs::permissions(flycast, fs::perms::owner_all);
	}

	// ---- The servers ----

	const std::string TICKET = "0123456789abcdef0123456789abcdef";

	OnlineSite::Reply state(const std::string& name)
	{
		return { R"({"state":")" + name + "\"}" };
	}

	OnlineSite::Reply refusal()
	{
		static const std::vector<OnlineSite::Reply> replies = { { "", 403 }, { "", 429 }, { "", 500 }, { "", 503 }, { "not JSON" }, { "{}" }, { "" }, { "[1]" } };
		return replies[below(replies.size())];
	}

	OnlineSite::Reply opponent(const std::string& code, bool isHost)
	{
		const std::string name = pick({ "Bob", "\u00C9lo\u00EFse", "A name that is much too long", "", "a\\\"b" });
		const std::string avatar = oneIn(3) ? "" : R"(,"avatar":")" + pick({ "ninja", "cat", "nobody" }) + R"(","color":)" + std::to_string(below(9));
		return { R"({"state":"matched","opponent":")" + name + R"(","code":")" + code + R"(","role":")" + (isHost ? "host" : "join") + R"(","relay":"madrid","ping":)" + std::to_string(below(200)) + avatar + "}" };
	}

	// From the search to the match, with what can happen on the way
	void prepareSearch(const std::string& code, bool isHost)
	{
		const auto often = [](const std::string& page, const OnlineSite::Reply& reply)
		{
			for (size_t count = below(3); count > 0; --count)
				site.add(page, reply);
		};
		if (oneIn(8))
			site.add("/v1/search", refusal());
		site.add("/v1/search", { R"({"ticket":")" + TICKET + "\"}" });
		often("/v1/wait", state("waiting"));
		if (oneIn(5))
			site.add("/v1/wait", state("unknown"));
		if (oneIn(8))
			site.add("/v1/wait", { "", 200, true });
		if (oneIn(8))
			site.add("/v1/wait", refusal());
		if (oneIn(5))   // this one does not accept: ES looks for another one
		{
			site.add("/v1/wait", opponent("1111-2222", !isHost));
			often("/v1/accept", state("waiting"));
			site.add("/v1/accept", oneIn(2) ? state("refused") : state("unknown"));
		}
		site.add("/v1/wait", opponent(code, isHost));
		often("/v1/accept", state("waiting"));
		if (oneIn(8))
			site.add("/v1/accept", oneIn(2) ? refusal() : OnlineSite::Reply{ "", 200, true });
		site.add("/v1/accept", state("ready"));
		site.add("/v1/leave", oneIn(6) ? OnlineSite::Reply{ "", 200, false, true } : OnlineSite::Reply{ "{}" });
	}

	std::string hello(bool isReady, const std::string& game, const EsVersusPrints& prints)
	{
		std::string message;
		const EsVersusHello said = { isReady, prints, view(game) };
		es_versus_write_hello(&said, &message, Utils::RustText::append);
		return message;
	}

	std::string closing()
	{
		const int number = std::initializer_list<int>{ 4000, 4001, 4002, 4003, 1000, 4999 }.begin()[below(6)];
		return oneIn(6) ? "" : std::string{ static_cast<char>(number >> 8), static_cast<char>(number & 255) } + (oneIn(2) ? "a reason" : "");
	}

	using Line = OnlineRelay::Line;

	// What can always arrive, and changes nothing
	void addNoise(std::vector<Line>& lines, int hellos)
	{
		if (oneIn(3))
			lines.push_back({ OnlineRelay::Ping, "es", hellos });
		if (oneIn(4))
			lines.push_back({ OnlineRelay::Packets, std::string("\x00\x00\x01z", 4), hellos });
		if (oneIn(4))
			lines.push_back({ OnlineRelay::Packets, std::string(7000, '\x05'), hellos, 3 });
	}

	EsVersusPrints printsOf(const Versus& versus, FileData* game)
	{
		EsVersusPrints prints{};
		if (game != nullptr)
			VersusGames::readPrints(versus, game, prints);
		return prints;
	}

	// The other player, for this ES that is the host or not
	OnlineRelay::Plan otherPlayer(const Versus& versus, FileData* game, bool isHost)
	{
		OnlineRelay::Plan plan;
		if (oneIn(10))
			plan.refusal = std::initializer_list<int>{ 200, 403, 429, 500, 503 }.begin()[below(5)];
		plan.isSilent = oneIn(16);
		if (oneIn(12))   // nobody comes
			return plan;

		const auto add = [&plan](OnlineRelay::Kind kind, const std::string& content, int hellos)
		{
			addNoise(plan.lines, hellos);
			plan.lines.push_back({ kind, content, hellos, oneIn(4) ? 2 : 1 });
		};
		add(OnlineRelay::Text, "both", 0);
		EsVersusPrints prints = printsOf(versus, game);
		if (oneIn(8))
			prints.core ^= 1;
		if (oneIn(8))
			prints.game ^= 1;
		int hellos = isHost ? 1 : 0;
		if (oneIn(5))   // they leave, then come back
		{
			add(OnlineRelay::Text, "alone", hellos);
			add(OnlineRelay::Text, "both", hellos);
			hellos *= 2;
		}
		if (oneIn(8))
			add(OnlineRelay::Packets, hello(!isHost, versus.id, prints), hellos);   // the wrong one
		if (oneIn(6))
			add(OnlineRelay::Close, closing(), hellos);
		else if (oneIn(12))
			plan.lines.push_back({ OnlineRelay::Text, "", hellos, 1, true });
		else
			add(OnlineRelay::Packets, hello(isHost, oneIn(10) ? "unknown" : versus.id, prints), hellos);
		return plan;
	}

	// ---- The matches ----

	struct Player
	{
		std::vector<std::string> told;
		std::string givesUpAt;   // what ES tells then

		VersusProgress progress()
		{
			return { []
				{ return site.isCancelled.load(); }, [this](const std::string& text)
				{
					told.push_back(text);
					if (!givesUpAt.empty() && text.starts_with(givesUpAt))
						site.isCancelled = true; } };
		}

		void describe(const std::string& name) const
		{
			for (const std::string& text : told)
				say("  " + name + " reads " + text);
		}
	};

	std::string pathOf(FileData* game)
	{
		return game != nullptr ? fs::relative(game->getPath(), home).string() : "nothing";
	}

	void describe(const std::string& name, const std::shared_ptr<VersusMatch>& match, const std::string& error)
	{
		if (match == nullptr)
			return say("  " + name + ": no match, error '" + error + "'");
		const auto& room = match->room;
		say("  " + name + ": " + match->versus->id + " as " + match->nickname + ", password " + match->password + ", ticket " + match->ticket + ", ping " + std::to_string(match->ping) + (match->bridgePort != 0 ? ", port" : "") + ", error '" + error + "'");
		if (room)
			say("  " + name + " goes to " + room->address + (room->port != 0 ? ", port" : "") + ", game " + room->game + ", host '" + room->host + "'");
	}

	void describe(const std::string& name, const VersusJoin& join)
	{
		describe(name, join.match, join.error);
		say("  " + name + " has " + pathOf(join.game) + ", question '" + join.question + "'");
	}

	struct Chosen
	{
		std::shared_ptr<const Versus> versus;
		FileData* game = nullptr;
	};

	// A game that the player has
	Chosen chooseGame()
	{
		const auto games = VersusGames::load();
		for (int turn = 0; turn < 20; ++turn)
		{
			const auto& versus = games[below(games.size())];
			if (FileData* game = VersusGames::findGame(*versus); game != nullptr)
				return { versus, game };
		}
		return {};
	}

	std::string chooseCode()
	{
		return pick({ "7K3F-9QMT", "ABCD-EFGH", "0000-0001" });
	}

	void chooseGivingUp(Player& player)
	{
		if (oneIn(8))
			player.givesUpAt = pick({ "CHECKING", "LOOKING", "PLAYER FOUND", "CONNECTING", "WAITING" });
	}

	void playQuickMatch()
	{
		startStep("quick match");
		const auto [versus, game] = chooseGame();
		if (versus == nullptr)
			return;
		const bool isHost = oneIn(2);
		farRelays = oneIn(4) ? static_cast<unsigned>(below(16)) : 0;
		prepareSearch(chooseCode(), isHost);
		relay.prepare(otherPlayer(*versus, game, isHost));
		Player player;
		chooseGivingUp(player);
		say("  for " + versus->id + (isHost ? " as host" : ""));

		VersusSearch search(versus, game);
		std::string error;
		const auto match = search.run(player.progress(), error);
		player.describe("player");
		describe("match", match, error);
		const VersusOpponent& other = search.opponent();
		say("  opponent " + other.label() + ", code " + other.code + ", relay " + other.relay + ", avatar " + other.avatar + (other.isHost ? ", ES is the host" : ""));
		if (match == nullptr)
			search.leave();
	}

	void waitForFriend()
	{
		startStep("friend as host");
		const auto [versus, game] = chooseGame();
		if (versus == nullptr)
			return;
		relay.prepare(otherPlayer(*versus, game, true));
		Player player;
		const auto code = VersusCode::read(chooseCode());
		std::string error = "an old one";
		const auto match = VersusAgreement::host(versus, game, *code, std::chrono::seconds(20), player.progress(), error);
		describe("host", match, error);
	}

	void joinFriend()
	{
		startStep("friend as guest");
		const auto [versus, game] = chooseGame();
		if (versus == nullptr)
			return;
		relay.prepare(otherPlayer(*versus, game, false));
		Player player;
		const auto code = VersusCode::read(chooseCode());
		const VersusJoin join = VersusAgreement::join(*code, std::chrono::seconds(20), player.progress());
		describe("guest", join);
		if (join.match != nullptr)
		{
			VersusAgreement::accept(*join.match);
			rest(300);   // it is sent before the end
		}
	}

	// ---- What the emulators of both players say ----

	int localSocket(int type, uint16_t port, bool listens)
	{
		const int handle = socket(AF_INET, type, 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		address.sin_port = htons(port);
		const int yes = 1;
		setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
		const timeval patience = { 20, 0 };
		setsockopt(handle, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
		if (listens)
			return bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0 && listen(handle, 1) == 0 ? handle : -1;
		return connect(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0 ? handle : -1;
	}

	std::string receive(int handle, size_t size)
	{
		std::string bytes(size, '\0');
		size_t done = 0;
		while (done < size)
		{
			const ssize_t more = recv(handle, bytes.data() + done, size - done, 0);
			if (more <= 0)
				break;
			done += static_cast<size_t>(more);
		}
		bytes.resize(done);
		return bytes;
	}

	void give(int handle, const std::string& bytes)
	{
		for (size_t done = 0; done < bytes.size();)
		{
			const ssize_t more = send(handle, bytes.data() + done, bytes.size() - done, MSG_NOSIGNAL);
			if (more <= 0)
				return;
			done += static_cast<size_t>(more);
		}
	}

	std::string describeBytes(const std::string& bytes)
	{
		return std::to_string(bytes.size()) + " " + crcText(bytes);
	}

	// Two RetroArch: the headers, a name, the password that the bridge adds, then a game
	void playStream(const VersusMatch& host, const VersusMatch& guest)
	{
		const std::string state(50000 + below(50000), 's');
		const std::string keys(3000 + below(3000), 'k');
		const bool hasPassword = !oneIn(3);
		const int listener = localSocket(SOCK_STREAM, host.bridgePort, true);
		std::string heard;
		std::thread left([&]
		    {
			    const int game = accept(listener, nullptr, nullptr);
			    heard = "host hears " + hex(receive(game, 24));
			    give(game, std::string(12, 'H') + (hasPassword ? std::string("\x01\x02\x03\x04") : std::string(4, '\0')) + std::string(8, 'h'));
			    heard += " " + hex(receive(game, hasPassword ? 112 : 40));
			    give(game, state);
			    heard += " " + describeBytes(receive(game, keys.size()));
			    shutdown(game, SHUT_RDWR);
			    close(game); });
		const int game = localSocket(SOCK_STREAM, guest.bridgePort, false);
		give(game, std::string(24, 'G'));
		std::string line = "guest hears " + hex(receive(game, 24));
		give(game, std::string(40, 'n') + keys);
		line += " " + describeBytes(receive(game, state.size()));
		line += " then " + std::to_string(receive(game, 1).size());
		left.join();
		close(game);
		close(listener);
		say("  " + line);
		say("  " + heard);
	}

	// Two Flycast: a packet can be lost, so they say it again
	void playPackets(const VersusMatch& host, const VersusMatch& guest)
	{
		const std::array<int, 2> games = { localSocket(SOCK_DGRAM, host.bridgePort, false), localSocket(SOCK_DGRAM, guest.bridgePort, false) };
		std::array<std::set<std::string>, 2> heard;
		waitFor([&]
		    {
			    for (size_t side = 0; side < 2; ++side)
			    {
				    for (const char* word : { "one", "two", "three" })
					    give(games[side], (side == 0 ? "host " : "guest ") + std::string(word) + std::string(900, '.'));
				    std::array<char, 4096> packet{};
				    for (ssize_t size = recv(games[side], packet.data(), packet.size(), MSG_DONTWAIT); size > 0; size = recv(games[side], packet.data(), packet.size(), MSG_DONTWAIT))
					    heard[side].insert(describeBytes(std::string(packet.data(), static_cast<size_t>(size))));
			    }
			    return heard[0].size() >= 3 && heard[1].size() >= 3; });
		for (size_t side = 0; side < 2; ++side)
		{
			for (const std::string& packet : heard[side])
				say("  " + std::string(side == 0 ? "host" : "guest") + " hears " + packet);
			close(games[side]);
		}
	}

	// Two ES on this computer, which meet on the server
	void playTogether()
	{
		startStep("two players");
		const auto [versus, game] = chooseGame();
		if (versus == nullptr)
			return;
		OnlineRelay::Plan plan;
		plan.joinsPlayers = true;
		relay.prepare(plan);
		const auto code = VersusCode::read(chooseCode());
		Player hostPlayer;
		Player guestPlayer;
		VersusJoin join;
		std::thread guest([&]
		    {
			    join = VersusAgreement::join(*code, std::chrono::seconds(20), guestPlayer.progress());
			    if (join.match != nullptr)
				    VersusAgreement::accept(*join.match); });
		std::string error;
		auto match = VersusAgreement::host(versus, game, *code, std::chrono::seconds(60), hostPlayer.progress(), error);
		guest.join();
		describe("host", match, error);
		describe("guest", join);
		if (match != nullptr && join.match != nullptr)
		{
			if (versus->isFlycast)
				playPackets(*match, *join.match);
			else
				playStream(*match, *join.match);
			if (oneIn(3))   // ES says that it is still there
				rest(33000);
		}
		match.reset();
		join.match.reset();
		waitFor([]
		    { return relay.count() == 0; });
	}

	// ---- The search in the background ----

	struct Question
	{
		std::shared_ptr<VersusSearch> search;
		std::shared_ptr<VersusAnswer> answer;
	};
	std::vector<Question> questions;

	struct Page
	{
		std::string name;
		GuiVersusSearch::Work work;
	};
	std::vector<Page> pages;

	void updateUntil(const std::function<bool()>& isTrue)
	{
		for (int turn = 0; turn < 12000 && !isTrue(); ++turn)
		{
			window->update(5);
			rest(10);
		}
	}

	void playPages()
	{
		for (const Page& page : std::exchange(pages, {}))
		{
			Player player;
			VersusSearchResult result;
			page.work(player.progress(), result);
			player.describe("page");
			say("  page of " + page.name + (result.isRefused ? " is refused" : " ends"));
			describe("page", result.match, result.error);
		}
	}

	void searchInBackground()
	{
		startStep("search in the background");
		const auto [versus, game] = chooseGame();
		if (versus == nullptr)
			return;
		const bool isHost = oneIn(2);
		prepareSearch(chooseCode(), isHost);
		const bool isLong = oneIn(5);
		if (isLong)   // nobody for an hour
			for (int count = 0; count < 2; ++count)
				site.add("/v1/wait", { "", 200, false, true });
		relay.prepare(otherPlayer(*versus, game, isHost));
		const std::string reply = pick({ "yes", "yes", "no", "nothing", "stop" });
		say("  for " + versus->id + ", the player says " + reply);

		VersusWait::start(window, versus, game);
		say(std::string("  it ") + (VersusWait::isRunning(*versus) ? "runs" : "does not run"));
		updateUntil([&]
		    { return !questions.empty() || !VersusWait::isRunning(*versus); });
		for (const Question& question : std::exchange(questions, {}))
		{
			say("  question about " + question.search->opponent().label() + " for " + question.search->versus()->id);
			auto before = VersusReply::None;
			if (reply == "yes" && question.answer->compare_exchange_strong(before, VersusReply::Yes))
				VersusQuickMatch::meet(window, question.search);
			else if (reply == "no")
				question.answer->compare_exchange_strong(before, VersusReply::No);
			else if (reply == "stop")
				VersusWait::cancel();
		}
		updateUntil([&]
		    { return !VersusWait::isRunning(*versus); });
		VersusWait::stop();
		playPages();
	}

	// The interface stops during a game: the server must not give this player to somebody
	void searchDuringGame()
	{
		startStep("search during a game");
		const auto [versus, game] = chooseGame();
		if (versus == nullptr)
			return;
		site.add("/v1/search", { R"({"ticket":")" + TICKET + "\"}" });
		site.add("/v1/wait", { "", 200, false, true });
		site.add("/v1/leave", { "{}" });
		VersusWait::start(window, versus, game);
		const auto isAsked = [](const std::string& page)
		{ return [page]
		  { return site.asked(page) > 0; }; };
		updateUntil([&]
		    { return site.asked("/v1/wait") > 0 || !VersusWait::isRunning(*versus); });
		if (VersusWait::isRunning(*versus))
		{
			say(std::string("  the game starts: ") + (waitFor(isAsked("/v1/leave")) ? "ES leaves" : "nothing"));
			updateUntil([&]
			    { return site.asked("/v1/wait") > 1; });
			say("  and comes back");
			if (oneIn(2))
			{
				StoryClock::jump(3700);
				updateUntil([&]
				    { return !VersusWait::isRunning(*versus); });
			}
		}
		VersusWait::stop();
	}

	void startFromMenu()
	{
		startStep("from the menu");
		const auto [versus, game] = chooseGame();
		if (versus == nullptr)
			return;
		const bool isFriend = oneIn(2);
		prepareSearch(chooseCode(), true);
		relay.prepare(otherPlayer(*versus, game, true));
		if (isFriend)
			VersusMeeting::waitForFriend(window, versus, game, oneIn(6) ? "not a code" : chooseCode());
		else
			VersusQuickMatch::start(window, versus, game);
		playPages();
	}

	// ---- The ranking ----

	void waitForNews(const std::function<bool()>& isTrue)
	{
		say(waitFor(isTrue) ? "  the server knows" : "  the server was not told");
	}

	// Flycast writes what the memory has: both players are there, then who won
	void writeMemory(const std::string& cells)
	{
		const fs::path folder = fs::path(Paths::getCachePath()) / "versus";
		writeFile(folder / "sample.new", cells);
		fs::rename(folder / "sample.new", folder / "sample");
		rest(1500);
	}

	void followMatch()
	{
		startStep("a match for the ranking");
		const auto games = VersusGames::load();
		const auto versus = std::ranges::find_if(games, [](const auto& item)
		    { return item->isFlycast; });
		const std::string gain = R"("counted":)" + std::to_string(below(3)) + R"(,"rating":)" + std::to_string(1000 + below(900)) + "." + std::to_string(below(10)) + R"(,"change":)" + std::to_string(static_cast<int>(below(60)) - 30);
		if (oneIn(4))
			for (size_t count = 1 + below(5); count > 0; --count)
				site.add("/v1/news", refusal());
		if (oneIn(6))
			site.add("/v1/news", state("unknown"));
		site.add("/v1/news", { R"({"state":"open",)" + gain + "}" });

		VersusMatch match;
		match.versus = *versus;
		if (oneIn(2))
			match.room.emplace();
		EsVersusWatch* watch = VersusReferee::start(match, 0, Paths::getCachePath());
		if (watch == nullptr)
			return say("  no watch");
		VersusNews::start(window, TICKET, watch);
		for (size_t count = below(3); count > 0; --count)
		{
			const bool isWon = oneIn(2);
			writeMemory("01 01 00 00\n");
			writeMemory(isWon ? "01 01 01 00\n" : "01 01 00 01\n");
			writeMemory(oneIn(5) ? "00 00 00 00\n" : isWon ? "01 01 02 00\n"
			                                               : "01 01 00 02\n");
			writeMemory("01 01 00 00\n");
		}
		VersusNews::leave();
		site.add("/v1/news", { R"({"state":"over",)" + gain + "}" });
		const auto score = es_versus_finish(watch);
		say("  score " + std::to_string(score.won) + " " + std::to_string(score.lost) + " " + std::to_string(score.drawn) + " " + std::to_string(score.abandoned));
		rest(45000);   // four failures, or the end
		VersusNews::stop();
		say("  the player reads " + Utils::FileSystem::readAllText(Paths::getCachePath() + "/versus/say"));
		// how many times ES says the same thing depends on the clock
		for (const auto requests = StoryRequests::all().take(); const std::string& request : std::set<std::string>(requests.cbegin(), requests.cend()))
			say("  news " + request);
	}

	void describe(const EsVersusRecord& record, const std::string& name)
	{
		say("  " + name + ": " + std::to_string(record.rating) + ", " + std::to_string(record.won) + " " + std::to_string(record.lost) + " " + std::to_string(record.drawn));
	}

	void lookAtRanking()
	{
		startStep("rankings");
		const std::string answer = R"({"players":[{"name":"Ana","avatar":"cat","color":2,"rating":1500.6,"won":9,"lost":1,"drawn":2},{"name":"","rating":-3},3])" + pick({ "}", R"(,"you":{"place":3,"missing":0,"rating":1010,"won":2,"lost":3}})", R"(,"you":{"missing":4}})" });
		for (int count = 0; count < 3; ++count)
			site.add("/v1/ranking", oneIn(4) ? refusal() : OnlineSite::Reply{ answer });
		for (const auto& versus : VersusGames::load())
		{
			if (oneIn(2))
				continue;
			VersusRanking ranking(*versus);
			waitFor([&]
			    {
				    ranking.update();
				    return ranking.state() != VersusRanking::State::Asking; });
			say("  ranking of " + versus->id + ": " + std::to_string(static_cast<int>(ranking.state())) + ", place " + std::to_string(ranking.own().place) + ", missing " + std::to_string(ranking.own().missing) + (ranking.own().known ? ", known" : ""));
			describe(ranking.own().record, "own");
			for (const auto& player : ranking.players())
				describe(player.record, player.name + "/" + player.avatar + "/" + std::to_string(player.color));
		}

		site.add("/v1/players", oneIn(3) ? refusal() : OnlineSite::Reply{ R"({"duel":3,"kart":0,"naomi":"x"})" });
		site.add("/v1/players", { R"({"kart":12})" });
		VersusPlayers players;
		for (int answers = 0; answers < 2;)
		{
			if (!players.update(1000))
			{
				rest(10);
				continue;
			}
			++answers;
			for (const auto& versus : VersusGames::load())
				say("  " + std::to_string(players.waiting(*versus)) + " for " + versus->id);
		}
	}

	// ---- The profile ----

	void describeProfile()
	{
		const auto profile = OnlineProfile::load();
		if (profile)
			say("  profile " + profile->name + ", avatar " + std::to_string(profile->avatar) + " " + profile->avatarFile() + ", color " + std::to_string(profile->color) + " " + std::to_string(profile->background()) + ", code " + profile->friendCode);
		say("  named " + VersusGames::playerName() + ", key " + OnlineKey::own());
		for (const std::string& text : { ServiceState::online(), ServiceState::challenges(), ServiceState::achievements(), ServiceState::netplay(), ServiceState::romm() })
			say("  service " + text);
	}

	void changeProfile()
	{
		startStep("profile");
		SystemConf::getInstance()->set("global.netplay.nickname", pick({ "", " Someone ", "J\u00FCrgen", "x", "a \"quoted\" name" }));
		if (oneIn(5))
			OnlineProfile::erase();
		else if (oneIn(5))
			OnlineKey::change(OnlineKey::clean(pick({ "7k3f-9qmt-code-a1b2-x8yz", "too short", "ABCD EFGH JKMN PQRS TVWX" })));
		else
		{
			OnlineProfile profile = OnlineProfile::load().value_or(OnlineProfile::create());
			if (const std::string name = OnlineProfile::cleanName(pick({ "JyuRe", "a", "\u30CB\u30F3\u30B8\u30E3\u30FC", "one two-three_four" })); !name.empty())
				profile.name = name;
			profile.avatar = below(13);
			profile.color = below(7);
			profile.save();
		}
		describeProfile();
	}

	void changeKey()
	{
		startStep("key");
		const auto reply = []
		{ return oneIn(3) ? refusal() : OnlineSite::Reply{ "{}" }; };
		site.add("/v1/replace", reply());
		site.add("/v1/replace", reply());
		site.add("/v1/forget", reply());
		const std::string key = OnlineKey::own();
		for (int count = 0; count < 2; ++count)
		{
			const std::string next = OnlineNextKey::of(key);
			std::string error;
			VersusServer::replace(key, next, error);
			say("  from " + key + " to " + next + ", error '" + error + "'");
			if (error.empty())
			{
				OnlineNextKey::use(next);
				break;
			}
		}
		if (oneIn(3))
		{
			std::string error;
			VersusServer::forget(OnlineKey::own(), error);
			say("  forgotten, error '" + error + "'");
			OnlineProfile::erase();
		}
		describeProfile();
	}

	// ---- The files of the games ----

	void lookAtGames()
	{
		startStep("games");
		for (const auto& versus : VersusGames::load())
		{
			FileData* game = VersusGames::findGame(*versus);
			const VersusFiles files = VersusFiles::check(*versus, game);
			say("  " + versus->id + " " + versus->name + ": " + pathOf(game) + (files.isRight() ? ", right" : "") + (files.isDifferent() ? ", different" : "") + ", '" + files.summary() + "' '" + files.advice() + "', " + VersusProgram::notInstalled(*versus));
			if (game == nullptr)
				continue;
			EsVersusPrints prints{};
			const bool isRead = VersusGames::readPrints(*versus, game, prints);
			say("  prints " + std::to_string(prints.game) + " " + std::to_string(prints.core) + (isRead ? "" : " not read") + ", " + VersusGames::hostName(*VersusCode::read("7K3F-9QMT"), prints));
			VersusRoom room;
			room.game = pick({ "duel", "duelj", "Kart", "fight", "other" });
			room.prints = prints;
			FileData* found = nullptr;
			const auto match = VersusGames::find(room, found);
			say("  room " + room.game + ": " + (match != nullptr ? match->id : "nothing") + " " + pathOf(found));
			for (const EsVersusPrints theirs : { prints, EsVersusPrints{ static_cast<uint16_t>(prints.game + 1), prints.core }, EsVersusPrints{ prints.game, static_cast<uint16_t>(prints.core + 1) } })
				describe("join", VersusJoin::check(*versus, game, theirs));
		}
		describe("join", VersusJoin::check(*VersusGames::load().front(), nullptr, {}));
	}

	// ---- The challenges ----

	std::string challenge(const std::string& id, const std::string& more)
	{
		return R"({"format":1,"id":")" + id + R"(","name":"Name of )" + id + R"(","genre":"action","description":"Play","system":"arcade","core":"fbneo","games":["duel","coop"],"score":{"address":"c0a0","length":3,"format":"bcd","endian":"little"},"playing":{"address":"c0a5","value":1})" + more + "}";
	}

	void writeChallenges()
	{
		const fs::path data = Paths::getDataPath();
		writeFile(data / "resources/challenges/one.json", challenge("es-one", ""));
		writeFile(data / "resources/challenges/two.json", challenge("es-two", R"(,"end":"2020-01-01")"));
		writeFile(data / "resources/challenges/wrong.json", "{}");
		writeFile(data / "challenges/mine.json", challenge("mine", ""));
		writeFile(data / "challenges/same.json", challenge("shared", ""));
		writeFile(data / "challenges/damaged.json", "[");
		writeFile(data / "challenges/readme.md", "no");
		std::string runs;
		for (int number = 0; number < 12; ++number)
			runs += std::string(number > 0 ? "," : "") + R"({"challenge":")" + pick({ "es-one", "es-two", "mine", "shared", "server" }) + R"(","key":"run-)" + std::to_string(number) + R"(","time":)" + std::to_string(1500000000 + number) + R"(,"score":)" + std::to_string(below(9000)) + R"(,"seconds":)" + std::to_string(below(500)) + R"(,"finished":)" + (oneIn(3) ? "true" : "false") + R"(,"refused":")" + (oneIn(5) ? "continue" : "") + R"(","sent":)" + (oneIn(3) ? "true" : "false") + "}";
		writeFile(data / "challenges-history.json", "{\"runs\":[" + runs + "]}");
	}

	void prepareChallenges(const std::string& path)
	{
		const std::string scores = R"({"scores":[{"player":"Ana","score":1200},{"player":"Bob","score":9000,"finished":true},{"player":3}]})";
		const auto often = [](const OnlineSite::Reply& right)
		{ return oneIn(4) ? (oneIn(8) ? OnlineSite::Reply{ "", 200, false, true } : refusal()) : right; };
		site.add(path + "/challenges", often({ "{\"challenges\":[" + challenge("server", "") + "," + challenge("shared", "") + R"(,{"id":"wrong"}]})" }));
		for (const char* id : { "server", "shared" })
			for (int count = 0; count < 2; ++count)
				site.add(path + "/challenges/" + id + "/scores", often({ scores }));
		for (int count = 0; count < 2; ++count)
			site.add("/v1/scores", often({ R"({"players":[{"name":"Ana","score":8000,"finished":true},{"name":"Bob"}],"you":{"place":)" + std::to_string(below(4)) + R"(,"score":)" + std::to_string(below(9000)) + "}}" }));
	}

	void describe(const Challenges::Ranking& ranking)
	{
		say("  place " + std::to_string(ranking.own.place) + ", score " + std::to_string(ranking.own.score) + ", error '" + ranking.error + "'");
		for (const ChallengeScore& score : ranking.scores)
			say("  score " + score.player + " " + std::to_string(score.score) + (score.finished ? " finished" : ""));
	}

	void lookAtChallenges()
	{
		startStep("challenges");
		SystemConf& conf = *SystemConf::getInstance();
		const std::string path = pick({ "/mine", "/other" });
		conf.set(Challenges::CONF_URL, oneIn(4) ? pick({ "", "ftp://nowhere", "nothing" }) : " " + chosenServer + path + pick({ "", "/", "// " }));
		conf.set(Challenges::CONF_PLAYER, pick({ "", "Me", " A \"player\" " }));
		conf.set(Challenges::CONF_TOKEN, pick({ "", "secret" }));
		prepareChallenges(path);
		if (oneIn(3))
			writeChallenges();

		const Challenges::List list = Challenges::load();
		const std::string typed = conf.get(Challenges::CONF_URL);
		std::string address;
		es_challenges_normalize_url(Utils::RustText::view(typed), &address, Utils::RustText::append);
		say(std::string("  ") + (Challenges::hasServer() ? "with a server" : "without a server") + ", error '" + list.error + "', address '" + address + "'");
		for (const auto& item : list.challenges)
		{
			int64_t days = 0;
			FileData* game = Challenges::findGame(*item);
			say("  " + item->id + " of " + std::to_string(static_cast<int>(item->source)) + ", state " + std::to_string(static_cast<int>(item->state(days))) + ", " + pathOf(game) + (game != nullptr && Challenges::isRightVersion(*item, game) ? ", right" : ""));
			if (oneIn(4))
				continue;
			describe(Challenges::synchronize(*item));
			for (const ChallengeRun& run : Challenges::history().runs(item->id, item->isTimed))
				say("  run " + run.key + " " + std::to_string(run.score) + (run.sent ? " sent" : "") + (run.counts() ? "" : " refused"));
		}
	}

	void chooseSettings()
	{
		SystemConf& conf = *SystemConf::getInstance();
		conf.set("system.language", pick({ "fr_FR", "en_US", "en_US", "de_DE", "ja_JP" }));
		conf.set("global.versus.server", chosenServer);
		conf.set("global.retroachievements.username", pick({ "", "me" }));
		conf.setBool("global.retroachievements", oneIn(2));
		conf.setBool("global.netplay", oneIn(2));
		if (!oneIn(4))
			conf.set("global.online.key", "7K3F-9QMT-C0DE-A1B2-X8YZ");
	}
}   // namespace

// The pages that the scenario plays itself: there is no screen
void GuiVersusSearch::open(Window* /*window*/, const std::shared_ptr<const Versus>& versus, FileData* /*game*/, const Work& work)
{
	pages.push_back({ versus->id, work });
}

void GuiOnlineOpponent::show(Window* /*window*/, const std::shared_ptr<VersusSearch>& search, const std::shared_ptr<VersusAnswer>& answer)
{
	questions.push_back({ search, answer });
}

// online_scenario <folder> <number of the story> <port of the relay>
int main(int argc, char* argv[])
{
	if (argc != 4)
		return 2;
	std::signal(SIGPIPE, SIG_IGN);
	home = argv[1];
	generator.seed(std::strtoull(argv[2], nullptr, 10));
	report.open(home / "report.txt");
	chosenServer = std::string("http://127.0.0.1:") + argv[3];

	Paths::createUserDirectories();
	chooseSettings();
	Settings::getInstance()->setString("LogLevel", "debug");
	Settings::getInstance()->setBool("ThreadedLoading", false);
	Log::init();
	writeDefinitions();
	writeGames();
	writePrograms();
	writeChallenges();
	MetaDataList::initMetadata();
	window = new Window();
	CollectionSystemManager::init(window);
	ViewController::init(window);
	const int port = site.start();
	StoryRequests::all().server = "http://127.0.0.1:" + std::to_string(port);
	if (port <= 0 || !relay.start(std::atoi(argv[3])))
		return 3;
	say(std::string("load ") + (SystemData::loadConfig(nullptr) ? "done" : "failed"));

	using Action = void (*)();
	const std::vector<Action> actions = { playQuickMatch, playQuickMatch, playQuickMatch, waitForFriend, waitForFriend, joinFriend, joinFriend, playTogether, playTogether, searchInBackground, searchInBackground, searchDuringGame, startFromMenu, followMatch, lookAtRanking, changeProfile, changeProfile, changeKey, lookAtChallenges, lookAtChallenges };
	changeProfile();
	lookAtGames();
	for (int step = 0; step < 14; ++step)
		actions[below(actions.size())]();
	finishStep();
	SystemConf::getInstance()->saveSystemConf();
	Log::close();
	report.close();
	std::_Exit(0);   // the servers still run, and what is left of ES needs its window
}
