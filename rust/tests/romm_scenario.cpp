// Plays the same story with a made-up RomM server: pairing, synchronizations, lists, downloads, BIOS files, play
// sessions and saves. It is built twice, with the RomM code of v4.0.0 (reference/romm-v4.0.0), from before its port to
// Rust, and with the one of ES. romm_scenario_parity_tests.cpp runs both and compares what they did.

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "Gamelist.h"
#include "Genres.h"
#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "Window.h"
#include "es_rust.h"
#include "es_rust_romm_catalog.h"
#include "romm/RommAuth.h"
#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommCollections.h"
#include "romm/RommConfig.h"
#include "romm/RommDownloader.h"
#include "romm/RommMediaCache.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "services/httplib.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <mutex>
#include <random>
#include <regex>
#include <sched.h>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

// Those of main.cpp, which is not in this program
std::string gPlayVideo;
int gPlayVideoDuration = 0;
bool gRenderDemo = false;
std::string gRenderDemoCapture;
bool enable_startup_game = true;

// What std::thread::hardware_concurrency() reads. With one processor, one thread works: with several, the order of the
// games would change at each run
extern "C" int get_nprocs() noexcept
{
	return 1;
}

// Each look at the clock is in another second: the saves that are put aside have a folder by second, and a story is fast
// enough to put several of them in one, sometimes
extern "C" time_t time(time_t* out) noexcept
{
	static std::atomic<time_t> last{ 0 };
	const time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
	time_t before = last;
	time_t next = 0;
	do
		next = std::max(now, before + 1);
	while (!last.compare_exchange_weak(before, next));
	if (out != nullptr)
		*out = next;
	return next;
}

// They were only in the headers in v4.0.0: this puts them in the program for the rest of ES
extern bool (*const inHeaders[])();
bool (*const inHeaders[])() = { Romm::RommCatalog::isActive, Romm::RommSync::isRunning };

#ifdef ROMM_V4
// The pages of ES call them, with the missing files chosen in Rust
namespace Romm
{
	using BiosProgress = std::function<void(const std::string& file)>;

	bool hasBiosReport();
	BiosDownloadResult downloadMissingBios(const std::string& system, bool hasReport, const BiosProgress& progress);
	BiosDownloadResult downloadAllFirmware(const BiosProgress& progress);
	long long getRemoteSize(const std::string& path);
	std::string mediaCacheText();

	bool hasBiosReport()
	{
		return false;
	}

	BiosDownloadResult downloadMissingBios(const std::string& system, bool hasReport, const BiosProgress& progress)
	{
		return downloadMissingBios(hasReport ? findMissingBios(system) : missingFirmwareForSystem(system), progress, nullptr);
	}

	BiosDownloadResult downloadAllFirmware(const BiosProgress& progress)
	{
		return downloadAllFirmware(progress, nullptr);
	}

	long long getRemoteSize(const std::string& path)
	{
		RemoteGame game;
		return RommCatalog::getRemoteGame(path, game) ? game.size : 0;
	}

	// Without the room that it takes: the page is not in the stories
	std::string mediaCacheText()
	{
		return "";
	}
}   // namespace Romm
#endif

namespace
{
	std::ofstream report;
	std::mt19937_64 generator;
	fs::path home;
	std::string server;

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

	// The same for a text in both programs, unlike std::hash
	uint64_t hashOf(const std::string& text)
	{
		uint64_t hash = 14695981039346656037ULL;
		for (const char c : text)
			hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
		return hash ^ (hash >> 29);
	}

	void writeFile(const fs::path& path, const std::string& content)
	{
		fs::create_directories(path.parent_path());
		std::ofstream(path, std::ios::binary) << content;
		// The dates are sent to the server: always the same ones for the files that this program makes
		fs::last_write_time(path, std::chrono::file_clock::from_sys(std::chrono::sys_seconds(std::chrono::seconds(1700000000 + hashOf(path.string()) % 1000000))));
	}

	std::string quoted(const std::string& text)
	{
		std::string result = "\"";
		for (const char c : text)
		{
			if (c == '"' || c == '\\')
				result += '\\';
			if (static_cast<unsigned char>(c) < 32)
			{
				char code[8];
				std::snprintf(code, sizeof(code), "\\u%04x", static_cast<unsigned int>(c));
				result += code;
			}
			else
				result += c;
		}
		return result + "\"";
	}

	// The fields of an object. Some are missing, null, or of another kind than what ES expects
	class Object
	{
	  public:
		Object& add(const std::string& name, const std::string& value, bool isNeeded = false)
		{
			if (!isNeeded && oneIn(12))
				return *this;
			mText += (mText.empty() ? "" : ",") + quoted(name) + ":" + (!isNeeded && oneIn(40) ? pick({ "null", "[]", "{}", "\"\"", "-1", "true", "\"text\"" }) : value);
			return *this;
		}

		Object& number(const std::string& name, long long value, bool isNeeded = false)
		{
			return add(name, std::to_string(value), isNeeded);
		}

		Object& text(const std::string& name, const std::string& value, bool isNeeded = false)
		{
			return add(name, quoted(value), isNeeded);
		}

		std::string done() const
		{
			return "{" + mText + "}";
		}

	  private:
		std::string mText;
	};

	std::string array(const std::vector<std::string>& items)
	{
		std::string result = "[";
		for (size_t i = 0; i < items.size(); ++i)
			result += (i == 0 ? "" : ",") + items[i];
		return result + "]";
	}

	struct Platform
	{
		const char* slug;
		const char* system;
		std::vector<std::string> extensions;
	};

	// The last ones have no system in ES, or only through a binding
	const std::vector<Platform> PLATFORMS = {
		{ "snes", "snes", { ".sfc", ".zip", ".SMC", ".txt" } },
		{ "psx", "psx", { ".cue", ".m3u", ".chd", ".bin" } },
		{ "switch", "switch", { ".nsp", ".xci" } },
		{ "nds", "nds", { ".nds", ".zip" } },
		{ "arcade", "mame", { ".zip", ".7z" } },
		{ "mine", "megadrive", { ".md", ".zip" } },
		{ "nothing", "", { ".rom" } },
	};

	// What the server has. It changes between the synchronizations
	class Library
	{
	  public:
		std::string platforms;
		std::string bindings;
		std::string collections;
		std::string smartCollections;
		std::string firmware;
		std::map<int, std::vector<std::string>> games;   // by platform
		std::map<int, std::string> ids;                  // the text of a game, by id
		std::map<int, std::string> stored;

		void make(int version)
		{
			games.clear();
			ids.clear();
			stored.clear();
			std::vector<std::string> list;
			for (size_t p = 0; p < PLATFORMS.size(); ++p)
			{
				const int id = static_cast<int>(p) + 1;
				if (oneIn(9))
					continue;
				for (size_t i = below(version % 2 == 0 ? 9 : 14); i > 0; --i)
					addGame(id, id * 100 + static_cast<int>(below(25)), PLATFORMS[p]);
				list.push_back(Object().number("id", id, true).text("slug", PLATFORMS[p].slug, true).text("fs_slug", pick({ "", "roms", "MINE", "snes" })).number("rom_count", static_cast<long long>(games[id].size())).done());
			}
			platforms = array(list);
			bindings = "{\"PLATFORMS_BINDING\":" + (oneIn(6) ? pick({ "null", "[]", "{\"mine\":3}" }) : std::string(R"({"mine":"megadrive","MINE":"genesis"})")) + "}";
			collections = makeCollections(false);
			smartCollections = makeCollections(true);
			firmware = makeFirmware();
		}

	  private:
		static std::string title()
		{
			std::string name = pick({ "Game", "Zelda", "Game", "\xC3\xA9t\xC3\xA9", "A & B", "A <i>", "It's", "Two  spaces", "100%", "#1", "Mario", "Q?" });
			if (oneIn(2))
				name += pick({ " (USA)", " (Europe) (Rev 1)", " [!]", " (Disc 1)", " (Disc 2)", " - \"Quotes\"", " 2", "+" });
			return name;
		}

		static std::string hex(size_t length)
		{
			std::string text;
			while (text.size() < length)
				text += "0123456789abcdefABCDEF"[below(22)];
			return text;
		}

		static std::string media(int id, const std::string& name)
		{
			const std::string version = std::to_string(1 + below(2));
			switch (below(10))
			{
			case 0:
				return "";
			case 1:
				return "https://elsewhere.example/" + name + ".png";
			case 2:
				return "/assets/romm/resources/roms/1/" + std::to_string(id) + "/" + name + ".png?ts=2026-01-0" + version;
			default:
				return "roms/1/" + std::to_string(id) + "/" + name + "/" + name + pick({ ".png", ".jpg", ".png?ts=1", ".PNG", "" });
			}
		}

		void addGame(int platform, int id, const Platform& kind)
		{
			const std::string name = title();
			const std::string extension = kind.extensions[below(kind.extensions.size())];
			const bool hasSeveral = oneIn(3);
			const std::string fileName = hasSeveral ? name : name + extension;
			const std::string folder = "roms/" + std::string(kind.slug);

			std::vector<std::string> files;
			long long total = 0;
			const auto addFile = [&](const std::string& path, const std::string& category)
			{
				const std::string content = contentOf(static_cast<int>(id * 20 + files.size()));
				total += static_cast<long long>(content.size());
				Object file;
				file.number("id", static_cast<long long>(id * 20 + files.size()), true).text("file_name", fs::path(path).filename().string(), true);
				file.text("full_path", folder + "/" + (hasSeveral ? fileName + "/" : "") + path, true).number("file_size_bytes", static_cast<long long>(content.size()));
				if (!category.empty() || oneIn(3))
					file.add("category", category.empty() ? "null" : quoted(category));
				if (oneIn(20))
					file.add("missing_from_fs", "true");
				files.push_back(file.done());
			};
			if (!hasSeveral)
				addFile(fileName, "");
			else
			{
				const size_t count = 1 + below(5);
				for (size_t i = 0; i < count; ++i)
				{
					const std::string disc = name + (count > 1 ? " (Disc " + std::to_string(i + 1) + ")" : "");
					addFile((oneIn(4) ? "Disc/" : "") + disc + kind.extensions[oneIn(5) ? below(kind.extensions.size()) : 0], "");
					if (std::string(kind.slug) == "psx")
						addFile(disc + ".bin", "");
				}
				if (oneIn(3))
					addFile(name + ".m3u", "");
				if (oneIn(3))
					addFile("update/" + name + " [v1].nsp", "update");
				if (oneIn(3))
					addFile("dlc/" + name + " [DLC].nsp", "dlc");
				if (oneIn(6))
					addFile("manual/book.pdf", "manual");
				if (oneIn(12))
					addFile("../outside.sfc", "");
			}

			Object game;
			game.number("id", id, true).number("platform_id", platform, true).text("fs_name", fileName, true).text("fs_name_no_ext", name);
			game.text("full_path", folder + "/" + fileName).add("files", array(files), true).add("has_multiple_files", hasSeveral ? "true" : "false", true);
			game.number("fs_size_bytes", total).text("name", oneIn(5) ? "" : title()).text("summary", pick({ "", "A game.", "Line 1\nLine 2", "<b>&amp;</b>", "\xC3\x89t\xC3\xA9 \"quoted\"" }));
			game.text("updated_at", "2026-" + pick({ "01", "06", "12" }) + "-" + pick({ "01", "15", "28" }) + "T10:00:0" + std::to_string(below(10)) + pick({ "Z", "+00:00", ".123456+00:00", "" }));
			if (oneIn(15))
				game.add("missing_from_fs", "true");
			game.add("ra_id", oneIn(2) ? std::to_string(below(5000)) : "null").text("ra_hash", hex(32));
			game.text("path_cover_small", media(id, "small")).text("path_cover_large", media(id, "big")).text("path_manual", media(id, "manual")).text("path_video", media(id, "video"));
			game.add("merged_screenshots", array({ quoted(media(id, "shot0")), quoted(media(id, "shot1")) }));
			for (const char* source : { "ss_metadata", "gamelist_metadata" })
			{
				Object paths;
				for (const char* field : { "marquee_path", "box2d_path", "box2d_back_path", "box3d_path", "fanart_path", "title_screen_path", "logo_path", "miximage_path", "miximage_v2_path", "physical_path", "box2d_side_path", "bezel_path", "video_path", "video_normalized_path" })
					if (oneIn(2))
						paths.text(field, media(id, std::string(field).substr(0, std::string(field).size() - 5)));
				if (oneIn(2))
					game.add(source, paths.done());
			}
			Object about;
			about.add("genres", array({ quoted("Action"), quoted(pick({ "Platform", "Puzzle", "Sports / Racing" })) })).add("companies", array({ quoted("Nintendo"), quoted("Other") }));
			about.add("developers", array({ quoted("Dev & Co") })).add("publishers", array({ quoted("Publisher") })).number("first_release_date", 700000000000LL + static_cast<long long>(below(1000)) * 86400000LL);
			about.add("average_rating", std::to_string(static_cast<double>(below(1000)) / 10)).text("player_count", pick({ "1", "1-4", "2", "" }));
			game.add("metadatum", about.done());

			const std::string text = game.done();
			if (ids.count(id) > 0)
				return;
			ids[id] = text;
			games[platform].push_back(text);

			std::vector<std::string> medias;
			for (const char* path : { "small/small.png", "small/small.jpg", "big/big.png", "marquee/marquee.png", "box2d/box2d.png", "logo/logo.png", "shot0/shot0.png", "box3d/box3d.jpg", "fanart/fanart.png" })
				if (!oneIn(4))
					medias.push_back(Object().text("path", "roms/1/" + std::to_string(id) + "/" + path).number("size_bytes", static_cast<long long>(below(100000))).done());
			if (!oneIn(8))
				stored[id] = Object().number("rom_id", id, true).add("media", array(medias)).done();
		}

		std::string makeCollections(bool isSmart) const
		{
			std::vector<std::string> list;
			for (size_t i = below(5); i > 0; --i)
			{
				std::vector<std::string> roms;
				for (const auto& game : ids)
					if (oneIn(3))
						roms.push_back(std::to_string(game.first));
				if (oneIn(3))
					roms.push_back("999999");
				Object collection;
				collection.number("id", static_cast<long long>(i), true).text("name", pick({ "Best", "Best", "Favourites", "a/b", "RPG, and more", "\xC3\xA9t\xC3\xA9", "..", "mine" }), !oneIn(8)).add("rom_ids", array(roms));
				collection.add("is_favorite", !isSmart && oneIn(3) ? "true" : "false").number("user_id", static_cast<long long>(1 + below(2))).text("owner_username", pick({ "me", "other", "" })).text("updated_at", "2026-01-01T00:00:00");
				list.push_back(collection.done());
			}
			return array(list);
		}

		std::string makeFirmware() const
		{
			std::vector<std::string> list;
			for (size_t i = below(7); i > 0; --i)
				list.push_back(Object().number("id", static_cast<long long>(i) * (oneIn(10) ? 0 : 1), true).number("platform_id", static_cast<long long>(1 + below(8)), true).text("file_name", pick({ "scph1001.bin", "SCPH1001.BIN", "bios7.bin", "a b.rom", "sub/other.bin", "..", "neogeo.zip" }), true).text("md5_hash", oneIn(4) ? "0123456789ABCDEF0123456789abcdef" : hex(32)).number("file_size_bytes", static_cast<long long>(below(5000))).done());
			return array(list);
		}

	  public:
		static std::string contentOf(int file)
		{
			return std::string(1 + hashOf("file" + std::to_string(file)) % 400, static_cast<char>('a' + file % 26)) + std::to_string(file);
		}
	};

	// The answers only depend on the request and on how many times it was made
	class Server
	{
	  public:
		Library library;
		std::vector<std::string> requests;   // those of this step
		bool hasMediaRoute = true;
		static constexpr size_t failures = 25;   // one in this number of requests fails
		std::string sessions;

		bool start(int port)
		{
			mServer.Get(".*", [this](const httplib::Request& request, httplib::Response& answer)
			    {
				note(request);
				if (!fails(request, answer))
					give(request, answer); });
			mServer.Post(".*", [this](const httplib::Request& request, httplib::Response& answer)
			    {
				note(request);
				takePost(request, answer); });
			if (!mServer.bind_to_port("127.0.0.1", port))
				return false;
			std::thread([this]
			    { mServer.listen_after_bind(); })
			    .detach();   // it runs until the end
			while (!mServer.is_running())
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			return true;
		}

		bool hasRequests()
		{
			std::unique_lock<std::mutex> lock(mMutex);
			return !requests.empty();
		}

		void describe(const std::string& step)
		{
			std::unique_lock<std::mutex> lock(mMutex);
			std::sort(requests.begin(), requests.end());   // several threads make them
			for (const std::string& request : requests)
				say(step + " request " + request);
			requests.clear();
		}

	  private:
		void give(const httplib::Request& request, httplib::Response& answer) const
		{
			const std::map<std::string, std::string> texts = {
				{ "/api/platforms", library.platforms },
				{ "/api/config", library.bindings },
				{ "/api/collections", library.collections },
				{ "/api/collections/smart", library.smartCollections },
				{ "/api/firmware", library.firmware },
				{ "/api/users/me", R"({"id":1,"username":"mario"})" },
				{ "/api/heartbeat", R"({"SYSTEM":{"VERSION":"5.1.0"}})" },
			};
			const auto text = texts.find(request.path);
			if (text != texts.cend())
				answer.set_content(text->second, "application/json");
			else if (request.path == "/api/roms")
				giveGames(request, answer);
			else if (request.path == "/api/roms/media")
				giveMedias(request, answer);
			else if (request.path.rfind("/api/roms/", 0) == 0 && request.path.find("/content/") != std::string::npos)
				giveContent(request, answer);
			else if (request.path.rfind("/api/saves/", 0) == 0 && toNumber(request.path.substr(11)) % 3 != 0)
				answer.set_content(archiveOfSave(toNumber(request.path.substr(11))), "application/zip");
			else
				answer.set_content("content of " + request.path, "application/octet-stream");
		}

		void note(const httplib::Request& request)
		{
			std::string text = request.method + " " + request.target;
			if (request.get_header_value("Authorization") != "Bearer secret")
				text += " [" + request.get_header_value("Authorization") + "]";
			if (!request.files.empty())
				for (const auto& file : request.files)
					text += " " + file.second.name + "=" + file.second.filename + ":" + std::to_string(file.second.content.size()) + ":" + std::to_string(hashOf(file.second.content));
			else if (!request.body.empty())
				text += " " + request.body;
			if (request.path == "/api/roms/media" && !hasMediaRoute)
				return;   // the threads ask it until one of them gets the answer
			std::unique_lock<std::mutex> lock(mMutex);
			requests.push_back(text);
		}

		bool fails(const httplib::Request& request, httplib::Response& answer)
		{
			int count = 0;
			{
				std::unique_lock<std::mutex> lock(mMutex);
				count = mCounts[request.target]++;
			}
			if (request.path == "/api/roms/media")
				return false;   // what the other threads do would depend on when it fails
			if (request.path == "/api/platforms" || hashOf(request.target + "#" + std::to_string(count)) % failures > 0)
				return false;   // ES asks for the platforms several times, and waits
			const int codes[] = { 500, 404, 503, 422 };
			answer.status = codes[hashOf(request.target) % 4];
			answer.set_content(R"({"detail":"No luck"})", "application/json");
			return true;
		}

		static int toNumber(const std::string& text)
		{
			return std::atoi(text.c_str());
		}

		void giveGames(const httplib::Request& request, httplib::Response& answer) const
		{
			const auto games = library.games.find(toNumber(request.get_param_value("platform_ids")));
			std::vector<std::string> items;
			size_t total = 0;
			if (games != library.games.cend())
			{
				total = games->second.size();
				const size_t offset = static_cast<size_t>(toNumber(request.get_param_value("offset")));
				for (size_t i = offset; i < std::min(total, offset + 5); ++i)   // less than what ES asks
					items.push_back(games->second[i]);
			}
			answer.set_content("{\"items\":" + array(items) + ",\"total\":" + std::to_string(total) + "}", "application/json");
		}

		void giveMedias(const httplib::Request& request, httplib::Response& answer) const
		{
			if (!hasMediaRoute)
			{
				answer.status = 422;
				return;
			}
			std::vector<std::string> items;
			for (size_t i = 0; i < request.get_param_value_count("rom_ids"); ++i)
			{
				const auto game = library.stored.find(toNumber(request.get_param_value("rom_ids", i)));
				if (game != library.stored.cend())
					items.push_back(game->second);
			}
			answer.set_content("{\"items\":" + array(items) + "}", "application/json");
		}

		// The save of a game with several files. RomM keeps the archive as ES sent it
		static std::string archiveOfSave(int number)
		{
			const fs::path folder = home / "archives" / std::to_string(number);
			const std::vector<std::string> names = number % 5 == 0 ? std::vector<std::string>{ "../outside", "Game.srm" } : std::vector<std::string>{ "Game.rtc", "Game.srm", "folder/nvram" };
			std::vector<std::string> paths;
			std::vector<EsText> nameViews;
			std::vector<EsText> pathViews;
			for (size_t i = 0; i < names.size(); ++i)
			{
				paths.push_back((folder / std::to_string(i)).string());
				writeFile(paths.back(), names[i] + " of the save " + std::to_string(number));
			}
			for (size_t i = 0; i < names.size(); ++i)
			{
				nameViews.push_back(Utils::RustText::view(names[i]));
				pathViews.push_back(Utils::RustText::view(paths[i]));
			}
			std::string archive;
			es_romm_save_pack({ nameViews.data(), nameViews.size() }, { pathViews.data(), pathViews.size() }, &archive, Utils::RustText::append);
			return archive;
		}

		static void giveContent(const httplib::Request& request, httplib::Response& answer)
		{
			const int file = toNumber(request.get_param_value("file_ids"));
			const std::string name = request.path.substr(request.path.find("/content/") + 9);
			std::string content = Library::contentOf(file);
			if (name.size() > 4 && name.substr(name.size() - 4) == ".m3u" && file % 3 != 0)
				content = "#EXTM3U\r\n" + name.substr(0, name.size() - 4) + " (Disc 1).cue\r\n\r\n  Disc\\two.cue  \n../outside.cue\n/root.cue\n";
			answer.set_content(content, "application/octet-stream");
		}

		void takePost(const httplib::Request& request, httplib::Response& answer)
		{
			std::string text = "{}";
			if (request.path == "/api/auth/device/init")
				text = R"({"device_code":"dev\"ice","user_code":"ABCD-1234","verification_path":"/pair","verification_path_complete":"/pair?code=ABCD-1234","verification_uri":"/pair","interval":7,"expires_in":300})";
			else if (request.path == "/api/auth/device/token")
			{
				if (mAsked++ < 2)
				{
					answer.status = 400;
					text = mAsked == 1 ? R"({"detail":"authorization_pending"})" : R"({"detail":"slow_down"})";
				}
				else
					text = R"({"raw_token":"secret","access_token":"secret","token":"secret","expires_at":"2030-01-01T00:00:00Z","device_id":"device-1","scopes":["roms.read","assets.write"]})";
			}
			else if (request.path == "/api/client-tokens/exchange")
				text = R"({"raw_token":"secret","access_token":"secret","token":"secret","expires_at":null,"scopes":["roms.read"]})";
			else if (request.path == "/api/play-sessions")
			{
				const uint64_t luck = hashOf(request.body) % 5;
				answer.status = luck == 0 ? 403 : (luck == 1 ? 500 : 200);
				text = R"({"created_count":2,"skipped_count":1})";
			}
			else if (request.path == "/api/sync/negotiate")
				text = negotiate(request.body);
			else if (request.path == "/api/saves")
			{
				const uint64_t luck = hashOf(request.get_param_value("slot") + request.get_param_value("rom_id")) % 5;
				answer.status = luck == 0 ? 409 : (luck == 1 ? 500 : 200);
			}
			answer.set_content(text, "application/json");
		}

		static std::string negotiate(const std::string& body)
		{
			std::set<std::string> roms;
			const std::regex number("\"rom_id\":(\\d+)");
			for (std::sregex_iterator it(body.begin(), body.end(), number); it != std::sregex_iterator(); ++it)
				roms.insert((*it)[1]);
			const std::regex list("\"rom_ids\":\\[([0-9,]*)\\]");
			std::smatch match;
			if (std::regex_search(body, match, list))
			{
				const std::string text = match[1];
				const std::regex one("\\d+");
				for (std::sregex_iterator it(text.begin(), text.end(), one); it != std::sregex_iterator(); ++it)
					roms.insert(it->str());
			}
			const char* const actions[] = { "upload", "download", "conflict", "no_op", "delete", "download", "upload", "strange" };
			const char* const slots[] = { "battery", "state-0", "state-1", "state-auto", "battery", "state-", "", "other" };
			const char* const names[] = { "save.srm", "save.zip", "state.state1", "x.SAV" };
			std::vector<std::string> operations;
			for (const std::string& rom : roms)
				for (int i = 0; i < 3; ++i)
				{
					const uint64_t luck = hashOf(rom + "/" + std::to_string(i));
					operations.push_back("{\"action\":\"" + std::string(actions[luck % 8]) + "\",\"rom_id\":" + rom + ",\"save_id\":" + std::to_string((luck >> 8) % 50) + ",\"slot\":\"" + slots[(luck >> 16) % 8] + "\",\"file_name\":\"" + names[(luck >> 24) % 4] + "\",\"server_updated_at\":\"2026-05-05T05:05:05Z\"}");
				}
			operations.push_back(R"({"action":"upload","rom_id":123456,"slot":"battery"})");
			return "{\"session_id\":" + std::to_string(roms.size() % 3) + ",\"operations\":" + array(operations) + "}";
		}

		httplib::Server mServer;
		std::mutex mMutex;
		std::map<std::string, int> mCounts;
		int mAsked = 0;
	};

	Server romm;
	Window* window = nullptr;   // without a renderer

	void describe(const Romm::RommConfig& config)
	{
		std::string text = config.url + "|" + config.baseUrl() + "|" + config.token + "|" + config.tokenExpiresAt + "|" + config.username + "|" + config.deviceId + "|" + config.pairedUrl + "|" + config.scopes + "|" + config.image + "|" + config.cacheSize;
		for (const bool flag : { config.enabled, config.allowSelfSigned, config.syncFavorites, config.syncPlaySessions, config.syncSaves, config.isPaired(), config.isUsable(), config.hasScope("roms.read"), config.hasScope("roms"), config.clientDeviceId.empty() })
			text += flag ? "|yes" : "|no";
		for (const auto* list : { &config.syncMedia, &config.withRomMedia, &config.hiddenSystems, &config.collections })
		{
			text += "|";
			for (const std::string& item : *list)
				text += item + ",";
		}
		for (const auto& media : Romm::allMedia())
			text += std::string(config.fetchesFromLibrary(media.type) ? "L" : "-") + (config.fetchesWithRom(media.type) ? "R" : "-");
		say("config " + text);
	}

	// All that ES knows of a game, or nothing. isRemote: only if it is not on this device
#ifdef ROMM_V4
	std::string textOf(const Romm::RemoteGame& game)
	{
		std::string text = std::to_string(game.romId) + "|" + std::to_string(game.fileId) + "|" + std::to_string(game.size) + "|" + game.fileName + "|" + game.kind + "|" + game.folderName;
		for (const auto& part : game.parts)
			text += "|" + std::to_string(part.id) + ":" + part.path + ":" + std::to_string(part.size) + ":" + std::to_string(part.romId);
		for (const std::string& disc : game.discs)
			text += "|disc " + disc;
		for (size_t i = 0; i < static_cast<size_t>(Romm::Media::Count); ++i)
			if (!game.mediaUrl[i].empty() || !game.mediaFile[i].empty())
				text += "|" + std::to_string(i) + "=" + game.mediaUrl[i] + ">" + game.mediaFile[i];
		return text;
	}

	std::string knownOf(const std::string& path, bool isRemote)
	{
		Romm::RemoteGame game;
		const bool isKnown = isRemote ? Romm::RommCatalog::getRemoteGame(path, game) : Romm::RommCatalog::getKnownGame(path, game);
		return isKnown ? textOf(game) : "";
	}
#else
	std::string knownOf(const std::string& path, bool isRemote)
	{
		std::string text;
		es_romm_catalog_describe(Utils::RustText::view(path), isRemote, &text, Utils::RustText::append);
		return text;
	}
#endif

	std::vector<FileData*> games()
	{
		std::vector<FileData*> list;
		for (SystemData* system : SystemData::sSystemVector)
			if (system->isGameSystem() && !system->isCollection() && system->getRootFolder() != nullptr)
				for (FileData* game : system->getRootFolder()->getFilesRecursive(GAME))
					list.push_back(game);
		std::sort(list.begin(), list.end(), [](FileData* a, FileData* b)
		    { return a->getPath() < b->getPath(); });
		return list;
	}

	bool isDownloaded(const std::string& path)
	{
		std::ifstream list(Romm::getConfigDirectory() + "/downloaded.txt");
		for (std::string line; std::getline(list, line);)
			if (line == path)
				return true;
		return false;
	}

	void describe(FileData* game)
	{
		const std::string path = game->getPath();
		std::string text = "game " + path + "|" + std::to_string(Romm::RommCatalog::getRomId(path)) + (game->isRemote() ? "|remote" : "") + (game->getMetadata().wasChanged() ? "|changed" : "") + (isDownloaded(path) ? "|downloaded" : "");
		for (const auto& field : MetaDataList::getMDD())
			if (!game->getMetadata().get(field.id).empty())
				text += "|" + field.key + "=" + game->getMetadata().get(field.id);
		say(text);
		for (const bool isRemote : { true, false })
			if (const std::string known = knownOf(path, isRemote); !known.empty())
				say("  " + known);
	}

	void load()
	{
		Utils::FileSystem::FileSystemCache::reset();
		say(std::string("load ") + (SystemData::loadConfig(nullptr) ? "done" : "failed") + (Romm::RommCatalog::isActive() ? ", active" : ""));
		for (const char* name : { "snes", "psx", "switch", "nds", "mame", "megadrive", "none" })
			say(std::string("system ") + name + "|" + Romm::RommCatalog::getSystemFullName(name) + (Romm::RommCatalog::hasGamesFor(name) ? "|has games" : ""));
		for (SystemData* system : SystemData::sSystemVector)
			say("shown " + system->getName() + (system->isCollection() ? " (collection) " : " ") + std::to_string(system->getRootFolder()->getFilesRecursive(GAME).size()));
		for (FileData* game : games())
			describe(game);
		say("custom collections " + Settings::getInstance()->getString("CollectionSystemsCustom"));
	}

	void waitFor(const std::function<bool()>& isDone)
	{
		for (int i = 0; i < 6000 && !isDone(); ++i)
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	// Rust asks the system how many processors a thread can use: the threads that it starts have the same ones
	struct OneProcessor
	{
		cpu_set_t before;
		OneProcessor()
		{
			sched_getaffinity(0, sizeof(before), &before);
			cpu_set_t one;
			CPU_ZERO(&one);
			CPU_SET(std::max(sched_getcpu(), 0), &one);
			sched_setaffinity(0, sizeof(one), &one);
		}
		~OneProcessor()
		{
			sched_setaffinity(0, sizeof(before), &before);
		}
	};

	void synchronize(const std::string& step, bool isFirst = false)
	{
		// The saves would be synchronized at the same time as what follows: synchronizeSaves() does it
		const bool hasSaves = SystemConf::getInstance()->getBool("romm.syncsaves");
		SystemConf::getInstance()->setBool("romm.syncsaves", false);
		{
			const OneProcessor one;
			if (isFirst)
				Romm::RommSync::start(window);
			else
				say(step + (Romm::RommSync::requestSync(oneIn(2)) ? "" : " refused"));
		}
		waitFor([]
		    { return !Romm::RommSync::isRunning(); });
		say(step + " status " + Romm::RommSync::getStatus());
		SystemConf::getInstance()->setBool("romm.syncsaves", hasSaves);
		romm.describe(step);
	}

	void writeSystems()
	{
		std::string text = "<?xml version=\"1.0\"?>\n<systemList>\n";
		const auto add = [&text](const std::string& name, const std::string& extensions, const std::string& emulators)
		{
			text += "<system><name>" + name + "</name>" + (name == "nds" ? "" : "<fullname>System " + name + "</fullname>") + "<path>" + (home / "roms" / name).string() + (name == "psx" ? "/" : "") + "</path><extension>" + extensions + "</extension><command>true</command><platform>" + name + "</platform><theme>" + name + "</theme><emulators>" + emulators + "</emulators></system>\n";
			fs::create_directories(home / "roms" / name);
		};
		const std::string libretro = "<emulator name=\"libretro\"><cores><core default=\"true\">genesisplusgx</core></cores></emulator>";
		add("snes", ".sfc .SFC .smc .zip", "<emulator name=\"libretro\"><cores><core default=\"true\">snes9x</core></cores></emulator>");
		add("psx", ".cue .m3u\t.chd,.iso", libretro);
		add("switch", ".nsp .xci", "<emulator name=\"other\"><cores><core default=\"true\">other</core></cores></emulator>");
		add("nds", ".nds .zip", "<emulator name=\"melonds\"><cores><core default=\"true\">melonds</core></cores></emulator>");
		add("mame", ".zip .7z", "<emulator name=\"mame\"><cores><core default=\"true\">mame</core></cores></emulator>");
		add("megadrive", ".md .zip", libretro);
		writeFile(fs::path(Paths::getConfigPath()) / "es_systems.cfg", text + "</systemList>\n");
	}

	void chooseSettings()
	{
		SystemConf& settings = *SystemConf::getInstance();
		settings.set("romm.url", server + (oneIn(3) ? "/" : ""));
		settings.setBool("romm.enabled", !oneIn(15));
		for (const char* name : { "romm.favorites", "romm.playsessions", "romm.syncsaves" })
			settings.setBool(name, !oneIn(4));
		for (const auto& media : Romm::allMedia())
		{
			if (!media.imageOnly || oneIn(3))
			{
				if (oneIn(2))
					settings.setBool("romm.sync." + media.key, oneIn(2));
				if (oneIn(2))
					settings.setBool("romm.withrom." + media.key, oneIn(2));
			}
			if (!media.legacyConf.empty() && oneIn(3))
				settings.setBool(media.legacyConf, oneIn(2));
		}
		settings.set("romm.image", oneIn(3) ? "auto" : pick({ "box", "marquee", "cover", "mix", "mixv2", "screenshot", "manual", "nothing", "box3d" }));
		settings.set("romm.cachesize", pick({ "unlimited", "unlimited", "5000", "auto", "x" }));
		Romm::saveHiddenSystems(oneIn(3) ? std::set<std::string>{ "snes", "zz", "mame" } : std::set<std::string>{});
		std::set<std::string> collections;
		for (const char* key : { "c1", "c2", "c3", "c4", "s1", "s2", "s3" })
			if (!oneIn(3))
				collections.insert(key);
		Romm::saveSelectedCollections(collections);
		Settings::getInstance()->setBool("ParseGamelistOnly", oneIn(4));
		say("hidden " + settings.get("romm.hiddensystems") + ", collections " + settings.get("romm.collections"));
	}

	void pair()
	{
		const Romm::ServerInfo info = Romm::probeServer(oneIn(5) ? " " : server, false);
		say("server " + info.version + "|" + info.error + (info.reachable ? "|reachable" : "") + (info.supportsDevicePairing ? "|pairs" : ""));
		Romm::RommConfig config = Romm::RommConfig::load();
		describe(config);
		std::string error;
		if (oneIn(3))
			say(std::string("exchange ") + (Romm::exchangePairingCode(config, pick({ " 12\"34 ", "1234", "  " }), error) ? "done " : "failed ") + error);
		else
		{
			const Romm::PairingRequest request = Romm::startDevicePairing(config);
			say("pairing " + request.deviceCode + "|" + request.userCode + "|" + request.pairingPageUrl + "|" + request.verificationUrl + "|" + std::to_string(request.interval) + "|" + std::to_string(request.expiresIn) + "|" + request.error);
			for (int i = 0; i < 4; ++i)
				say("answer " + std::to_string(static_cast<int>(Romm::pollDevicePairing(config, request.deviceCode, error))) + " " + error);
		}
		config = Romm::RommConfig::load();
		describe(config);
		if (!config.isPaired())
		{
			config.token = "secret";
			config.pairedUrl = config.baseUrl();
			config.deviceId = oneIn(2) ? "a device" : "";
			config.saveCredentials();
			describe(Romm::RommConfig::load());
		}
		romm.describe("pairing");
	}

	// Games and files that were there before RomM
	void addLocalFiles()
	{
		for (const auto& game : romm.library.ids)
		{
			const std::regex name("\"fs_name\":\"((?:[^\"\\\\]|\\\\.)*)\"");
			std::smatch match;
			if (!oneIn(6) || !std::regex_search(game.second, match, name))
				continue;
			const std::string file = match[1];
			if (file.find('\\') != std::string::npos || file.find('.') == std::string::npos)
				continue;
			const size_t platform = static_cast<size_t>(game.first / 100 - 1);
			if (platform < PLATFORMS.size() && PLATFORMS[platform].system[0] != '\0')
				writeFile(home / "roms" / PLATFORMS[platform].system / file, "already here");
		}
		writeFile(home / "roms/snes/Mine.sfc", "mine");
		writeFile(fs::path(Paths::getDataPath()) / "collections/custom-Best.cfg", "./mine\n");
		writeFile(fs::path(Paths::getConfigPath()) / "es_savestates.cfg", "<savestates><emulator name=\"libretro\"><directory>{{system}}</directory><file>{{romfilename}}.state{{slot}}</file><image>{{romfilename}}.state{{slot}}.png</image><autofile>{{romfilename}}.state.auto</autofile><autoimage>{{romfilename}}.state.auto.png</autoimage></emulator></savestates>");
	}

	void addSaves()
	{
		const fs::path saves = Paths::getSavesPath();
		for (FileData* game : games())
		{
			if (game->isRemote())
				continue;
			const std::string stem = fs::path(game->getPath()).stem().string();
			const fs::path folder = saves / game->getSystem()->getName();
			if (oneIn(2))
				writeFile(folder / (stem + pick({ ".srm", ".sav", ".rtc", ".SRM" })), "save of " + stem);
			if (oneIn(3))
				writeFile(folder / (stem + ".srm"), "another save of " + stem);
			if (oneIn(5))
				writeFile(saves / "mame/nvram" / stem / "nvram", "memory");
			for (const char* state : { ".state", ".state1", ".state.auto", ".state12" })
				if (oneIn(3))
				{
					writeFile(folder / (stem + state), std::string("state ") + state + stem);
					if (oneIn(2))
						writeFile(folder / (stem + state + ".png"), "image");
				}
		}
	}

	void download()
	{
		size_t count = 0;
		for (FileData* game : games())
		{
			if (!game->isRemote() || !oneIn(2) || ++count > 25)
				continue;
			const std::string path = game->getPath();
			std::string error;
			bool isStrange = false;   // a small file can be complete before its progress is told
			const bool isDone = Romm::downloadGame(
			    path, [&isStrange](int percent, long long bytes)
			    { isStrange = isStrange || percent < -2 || percent > 100 || bytes < 0; },
			    nullptr, error);
			if (isStrange)
				say("strange progress");
			say("download " + path + (isDone ? " done " : " failed ") + error);
			if (!isDone)
				continue;
			Romm::onGameDownloaded(game, false);
			describe(game);
			if (oneIn(3))
			{
				Romm::onGameDeleting(game);
				fs::remove_all(path);
				say(std::string("deleted") + (Romm::onGameDeleted(game) ? " and offered again" : ""));
				describe(game);
			}
		}
		std::string error;
		say(std::string("unknown game ") + (Romm::downloadGame((home / "roms/snes/Nothing.sfc").string(), nullptr, nullptr, error) ? "done " : "failed ") + error);
		romm.describe("downloads");
	}

	void describe(const Romm::BiosDownloadResult& result)
	{
		say("bios " + std::to_string(result.downloaded) + "|" + std::to_string(result.notAvailable) + "|" + std::to_string(result.failed));
	}

	void getBios()
	{
		const auto progress = [](const std::string& file)
		{ say("bios file " + file); };

		say("firmware " + std::to_string(Romm::firmwareCount()));
		for (const char* system : { "psx", "none", "snes", "", "psx" })
			for (const bool hasReport : { false, true })
			{
				if (oneIn(2))
					fs::remove_all(Paths::getBiosPath());
				say(std::string("of \"") + system + (hasReport ? "\", reported" : "\""));
				describe(Romm::downloadMissingBios(system, hasReport, progress));
			}
		for (FileData* game : games())
		{
			if (oneIn(8))
				Romm::markBiosChecked(game);
			if (Romm::shouldCheckBiosAtLaunch(game))
				say("bios to check for " + game->getPath());
		}
		Romm::BiosDownloadResult (*const getAll)(const Romm::BiosProgress&) = Romm::downloadAllFirmware;
		describe(getAll(progress));
		describe(getAll(progress));
		romm.describe("bios");
	}

	void play()
	{
		for (FileData* game : games())
		{
			if (Romm::RommCatalog::getRomId(game->getPath()) > 0 ? oneIn(2) : oneIn(8))
			{
				const time_t start = static_cast<time_t>(1750000000 + below(100000));
				Romm::RommPlaySessions::record(game->getPath(), start, start + static_cast<time_t>(below(500)) - 20);
				// It is sent in another thread, that stop() interrupts
				const size_t count = Romm::RommPlaySessions::pendingCount();
				if (count > 0)
					waitFor([]
					    { return romm.hasRequests(); });
				std::this_thread::sleep_for(std::chrono::milliseconds(count > 0 ? 100 : 0));
				Romm::RommPlaySessions::stop();
				romm.describe("session");
				say("sessions " + std::to_string(Romm::RommPlaySessions::pendingCount()) + (Romm::RommPlaySessions::missingPermission() ? " without permission" : ""));
			}
		}
		Romm::RommPlaySessions::flush();
		say("sessions " + std::to_string(Romm::RommPlaySessions::pendingCount()));
		romm.describe("sessions");
	}

	void synchronizeSaves()
	{
		addSaves();
		for (FileData* game : games())
		{
			if (oneIn(3))
			{
				Romm::SaveConflict conflict;
				std::string message;
				const auto check = Romm::RommSaves::beforeLaunch(game, conflict, message);
				say("before launch " + std::to_string(static_cast<int>(check)) + "|" + message + "|" + conflict.gamePath + "|" + conflict.gameName + "|" + conflict.localDate + "|" + conflict.remoteDate + "|" + std::to_string(conflict.count));
				if (!conflict.empty() && oneIn(2))
				{
					const bool useServer = oneIn(2);
					const bool isDone = Romm::RommSaves::resolve(game, useServer, message);
					say(std::string("resolved ") + (isDone ? "yes|" : "no|") + message);
				}
				romm.describe("save");
			}
		}
		std::string message;
		const bool isDone = Romm::RommSaves::syncAll(message);
		say(std::string("all saves ") + (isDone ? "yes|" : "no|") + message + "|" + Romm::RommSaves::getStatus());
		romm.describe("saves");
		Romm::RommSaves::markChecked("x");
		say(std::string("checked ") + (Romm::RommSaves::consumeChecked("x") ? "yes" : "no") + (Romm::RommSaves::consumeChecked("x") ? "yes" : "no"));
	}

	// The medias of a game that the player selects are downloaded if the cache does not have them
	void showGames()
	{
		for (const auto& media : Romm::allMedia())
			if (oneIn(2))
				fs::remove_all(Romm::getMediaCacheDir(Romm::RommConfig::load().baseUrl(), media.type));
		Utils::FileSystem::FileSystemCache::reset();
		std::vector<FileData*> shown;
		for (FileData* game : games())
			if (oneIn(2))
			{
				Romm::onGameShown(game);
				shown.push_back(game);
				std::this_thread::sleep_for(std::chrono::milliseconds(60));   // the last ones would be the first ones
			}
		std::this_thread::sleep_for(std::chrono::milliseconds(200));
		Romm::stopOnDemand();
		window->update(20);
		for (FileData* game : shown)
			describe(game);
		romm.describe("shown");
	}

	// Snapshots that no synchronization gives, such as the playlists beside their discs
	void writeStrangeSnapshot()
	{
		const auto attribute = [](const char* name, const std::string& value)
		{
			std::string text = std::string(" ") + name + "=\"";
			for (const char letter : value)
				text += letter == '&' ? "&amp;" : letter == '<' ? "&lt;" : letter == '"' ? "&quot;" : std::string(1, letter);
			return text + "\"";
		};
		std::string text = "<?xml version=\"1.0\"?>\n<rommLibrary version=\"1\" system=\"psx\">\n";
		for (int i = 1; i < 12; ++i)
		{
			const std::string kind = pick({ "loose", "loose", "sheet", "m3u", "folder", "", "ps3addons" });
			text += "<rom" + attribute("id", oneIn(12) ? pick({ "0", "x", "" }) : std::to_string(5000 + i)) + attribute("platform", "2") + attribute("fileId", std::to_string(i));
			if (!oneIn(12))
				text += attribute("file", pick({ "Loose", "Loose", "sub/Loose", "..", "Other" }) + std::to_string(i) + pick({ ".m3u", ".m3u", ".cue", ".chd", "" }));
			text += attribute("size", std::to_string(below(1000))) + attribute("updated", "2026-01-01T00:00:00Z");
			if (oneIn(5))
				text += attribute("inPlaylist", "5001");
			if (!kind.empty())
				text += attribute("kind", kind) + attribute("folder", kind == "m3u" && oneIn(4) ? "" : pick({ "Folder", "Folder 2", "a & b" }));
			text += attribute("cover", pick({ "", "/assets/a.png", "/api/roms/1/a.png" })) + attribute("coverFile", pick({ "", "5001.png", "5002.png" })) + attribute("coverSize", pick({ "0", "100" }));
			text += attribute("cheevosId", std::to_string(below(3))) + attribute("cheevosHash", pick({ "", "ABC" })) + ">\n";
			for (size_t part = below(4); part > 0; --part)
				text += "<part" + attribute("id", std::to_string(i * 10 + part)) + attribute("path", pick({ "Disc 1.cue", "Disc 2.cue", "sub/Disc 3.cue", "List.m3u" })) + attribute("size", std::to_string(below(300))) + attribute("rom", pick({ "0", "7000" })) + "/>\n";
			for (size_t disc = below(3); disc > 0; --disc)
				text += "<disc" + attribute("path", pick({ "Disc 1.cue", "a|b.cue", "x;y" })) + "/>\n";
			text += pick({ "", "<name>A name</name>", "<name>&lt;&amp;&gt;\"'</name>" }) + pick({ "", "<desc>  spaces  </desc>", "<desc>two\nlines</desc>", "<desc>tab\there</desc>" });
			text += pick({ "", "<genre>Action</genre>", "<genre>Unknown genre</genre>" }) + pick({ "", "<rating>0.5</rating>" }) + "</rom>\n";
		}
		const fs::path library = Romm::getLibraryDir(Romm::RommConfig::load().baseUrl());
		fs::create_directories(library);
		writeFile(library / "psx.xml", text + "</rommLibrary>\n");
		if (oneIn(3))
			writeFile(library / "snes.xml", pick({ "<rommLibrary><rom id=\"1\" file=\"Game.nsp\"/><rom id=\"x\" file=\"B.nsp\"/><rom id=\"3\"/><other/></rommLibrary>", "<other><rom id=\"1\" file=\"Game.nsp\"/></other>", "<rommLibrary><rom", "" }));
	}

	void damageFiles()
	{
		const fs::path cache = Romm::getServerCacheDir(Romm::RommConfig::load().baseUrl());
		const fs::path config = Romm::getConfigDirectory();
		switch (below(7))
		{
		case 0:
			writeFile(config / "credentials.json", pick({ "{\"token\":", "[]", "{\"token\":5,\"username\":\"x\"}", "" }));
			break;
		case 1:
			writeFile(cache / "collections.xml", pick({ "<rommCollections><collection key=\"c1\" name=\"x\"><game system=\"snes\" file=\"Game.sfc\"/></collection><collection name=\"y\"/></rommCollections>", "<", "" }));
			break;
		case 2:
			writeFile(cache / "firmware.xml", pick({ "<rommFirmware><firmware id=\"1\" file=\"a.bin\" size=\"9999999999\"/><firmware id=\"0\" file=\"b\"/><firmware id=\"2\"/></rommFirmware>", "<x/>" }));
			break;
		case 3:
			writeFile(config / "downloaded.txt", "b\r\n\na\na\n  c  \n");
			break;
		case 4:
			writeFile(config / "play-sessions.txt", "101 5 9\nx\n102 9 5\n 103 1 2 \n101 5 9\n");
			break;
		case 5:
			writeFile(cache / "viewed.txt", "101 55\nx y\n102\n 103 99 \n-1 5\n");
			break;
		default:
			writeFile(config / "collections-owned.txt", "Best\n\n Gone \r\nmine");
			writeFile(fs::path(Paths::getDataPath()) / "collections/custom-Gone.cfg", "x\n");
			break;
		}
	}
}   // namespace

// romm_scenario <folder> <number of the story> <port of the server>
int main(int argc, char* argv[])
{
	if (argc != 4)
		return 2;
	std::signal(SIGPIPE, SIG_IGN);
	home = argv[1];
	generator.seed(std::strtoull(argv[2], nullptr, 10));
	server = std::string("http://127.0.0.1:") + argv[3];
	report.open(home / "report.txt");

	Paths::createUserDirectories();
	Settings::getInstance()->setString("LogLevel", "debug");
	Settings::getInstance()->setBool("CheckBiosesAtLaunch", true);
	Settings::getInstance()->setBool("ThreadedLoading", false);
	Log::init();
	writeSystems();
	MetaDataList::initMetadata();
	Genres::init();
	window = new Window();
	CollectionSystemManager::init(window);
	ViewController::init(window);

	romm.library.make(0);
	romm.hasMediaRoute = !oneIn(4);
	if (!romm.start(std::atoi(argv[3])))
		return 3;

	chooseSettings();
	pair();
	addLocalFiles();
	load();
	synchronize("first synchronization", true);
	load();
	showGames();
	download();
	synchronizeSaves();
	play();
	getBios();

	romm.library.make(1);
	chooseSettings();
	damageFiles();
	describe(Romm::RommConfig::load());
	synchronize("second synchronization");
	load();
	download();
	synchronizeSaves();

	writeStrangeSnapshot();
	load();
	download();
	synchronize("last synchronization");
	Romm::RommConfig::clearCredentials(oneIn(2));
	describe(Romm::RommConfig::load());
	load();

	Romm::stopOnDemand();
	Romm::RommSync::stop();
	Settings::getInstance()->saveFile();
	Log::close();
	report.close();
	std::_Exit(0);   // the server still runs, and what is left of ES needs its window
}
