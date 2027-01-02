// Plays the same story with made-up sites: searches of a player, searches of whole systems, the medias of the results.
// It is built twice, with the scrapers of v4.0.0 (reference/scrapers-v4.0.0), from before their port to Rust, and with
// those of ES. scenario_parity_tests.cpp runs both and compares what they did.

#include "FileData.h"
#include "Gamelist.h"
#include "Genres.h"
#include "CollectionSystemManager.h"
#include "HttpReq.h"
#include "Log.h"
#include "MetaData.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "Window.h"
#include "components/AsyncNotificationComponent.h"
#include "guis/GuiMsgBox.h"
#include "scraper_sites.h"
#include "scrapers/Scraper.h"
#include "scrapers/ScraperKeys.h"
#include "scrapers/ThreadedScraper.h"
#include "services/httplib.h"
#include "utils/FileSystemUtil.h"
#include "views/ViewController.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <mutex>
#include <queue>
#include <random>
#include <regex>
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

namespace
{
	std::ofstream report;
	std::mutex reporting;
	std::mt19937_64 generator;
	uint64_t story = 0;
	fs::path home;
	std::string server;
	std::atomic<time_t> later{ 0 };   // what is added to the clock

	void say(const std::string& text)
	{
		const std::unique_lock<std::mutex> lock(reporting);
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

	// What the player saw: several threads tell it
	std::multiset<std::string> shown;

	void show(const std::string& text)
	{
		const std::unique_lock<std::mutex> lock(reporting);
		shown.insert(text);
	}

	void describeShown(const std::string& step)
	{
		std::multiset<std::string> lines;
		{
			const std::unique_lock<std::mutex> lock(reporting);
			lines.swap(shown);
		}
		// v4.0.0 opens an empty box, and closes it, when a list cannot start
		const auto isTitle = [](const std::string& line)
		{ return line.starts_with("title "); };
		if (std::ranges::none_of(lines, isTitle))
			std::erase_if(lines, [](const std::string& line)
			    { return line == "a box" || line == "closed"; });
		for (const std::string& line : lines)
			say(step + " shows " + line);
	}

	// The requests that ES makes, written when it makes them: it can stop one before the server gets it
	class Requests
	{
	  public:
		static constexpr int URL = 10002;
		static constexpr int HEADERS = 10023;
		static constexpr int POST_SIZE = 30120;
		static constexpr int POST_CONTENT = 10165;

		void set(void* handle, int option, void* value)
		{
			const std::unique_lock<std::mutex> lock(mMutex);
			Request& request = mPrepared[handle];
			if (option == URL)
				request = { static_cast<const char*>(value), "", "", 0 };   // the handle can have the place of an old one
			else if (option == POST_SIZE)
				request.size = reinterpret_cast<size_t>(value);
			else if (option == POST_CONTENT)
				request.content.assign(static_cast<const char*>(value), request.size);
			else if (option == HEADERS)
			{
				struct Item   // curl_slist
				{
					const char* text;
					const Item* next;
				};
				for (const Item* item = static_cast<const Item*>(value); item != nullptr; item = item->next)
					request.options += std::string(" [") + item->text + "]";
			}
			else if (option < 10000)
				request.options += " " + std::to_string(option) + "=" + std::to_string(reinterpret_cast<intptr_t>(value));
			else if (option == 10018 || option == 10102 || option == 10319)
				request.options += " " + std::to_string(option) + "=" + static_cast<const char*>(value);
		}

		// Notes the request. https://site/page becomes http://127.0.0.1:port/times/site/page, where "times" is how many
		// times it was already made: nothing leaves this computer
		std::string send(void* handle)
		{
			const std::unique_lock<std::mutex> lock(mMutex);
			const Request request = mPrepared[handle];
			mPrepared.erase(handle);
			mSent.insert(request.address + request.options + (request.content.empty() ? "" : " " + request.content));
			const int times = mCounts[request.address + "\n" + request.content]++;
			const size_t start = request.address.find("://");
			return server + "/" + std::to_string(times) + "/" + (start == std::string::npos ? "no-site/" + request.address : request.address.substr(start + 3));
		}

		void describe(const std::string& step)
		{
			std::multiset<std::string> sent;   // several games can be looked for at the same time
			{
				const std::unique_lock<std::mutex> lock(mMutex);
				sent.swap(mSent);
			}
			for (const std::string& request : sent)
				say(step + " request " + request);
		}

	  private:
		struct Request
		{
			std::string address;
			std::string content;
			std::string options;
			size_t size = 0;
		};

		std::mutex mMutex;
		std::map<void*, Request> mPrepared;
		std::multiset<std::string> mSent;
		std::map<std::string, int> mCounts;
	};

	Requests requests;

	template <typename Function>
	Function* curl(const char* name)
	{
		return reinterpret_cast<Function*>(dlsym(RTLD_NEXT, name));
	}
}   // namespace

// What std::thread::hardware_concurrency() reads
extern "C" int get_nprocs() noexcept
{
	return 1;
}

extern "C" time_t time(time_t* out) noexcept
{
	const time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()) + later;
	if (out != nullptr)
		*out = now;
	return now;
}

// Twenty times faster: a site that is asked too often makes the scrapers wait for 15 seconds
extern "C" uint64_t SDL_GetTicks()
{
	static const auto start = std::chrono::steady_clock::now();
	return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count()) * 20;
}

// All the requests of ES go through these two
extern "C" int curl_easy_setopt(void* handle, int option, ...)
{
	static auto* const real = curl<int(void*, int, ...)>("curl_easy_setopt");
	va_list values;
	va_start(values, option);
	void* const value = va_arg(values, void*);   // a pointer or a number, they have the same size
	va_end(values);
	requests.set(handle, option, value);
	return real(handle, option, value);
}

extern "C" int curl_multi_add_handle(void* multi, void* handle)
{
	static auto* const setOption = curl<int(void*, int, ...)>("curl_easy_setopt");
	static auto* const real = curl<int(void*, void*)>("curl_multi_add_handle");
	setOption(handle, Requests::URL, requests.send(handle).c_str());
	return real(multi, handle);
}

// The box at the top of the screen and the messages, without a screen: only their texts
AsyncNotificationComponent::AsyncNotificationComponent(Window* window, bool actionLine)
    : RustThemeComponent(window), mPercent(-1)
{
	show(actionLine ? "a box with two lines" : "a box");
}

AsyncNotificationComponent::~AsyncNotificationComponent() = default;
void AsyncNotificationComponent::update(int /*deltaTime*/) {}
void AsyncNotificationComponent::render(const Transform4x4f& /*parentTrans*/) {}
void AsyncNotificationComponent::changeBehind(const Transform4x4f& /*place*/, const Vector2f& /*size*/) {}

void AsyncNotificationComponent::updateTitle(const std::string& text)
{
	if (!text.ends_with(" SCRAPING"))   // v4.0.0 has this one before the first game: it is never drawn
		show("title " + text);
}

void AsyncNotificationComponent::updateText(const std::string& text, const std::string& action)
{
	show("text " + text + "|" + action);
}

void AsyncNotificationComponent::updatePercent(int percent)
{
	show("percent " + std::to_string(percent));
}

void AsyncNotificationComponent::close()
{
	show("closed");
	mProgress.isClosing = true;
	mProgress.time = -1;
}

GuiMsgBox::GuiMsgBox(Window* window, const std::string& text, const std::string& name1, const std::function<void()>& /*func1*/, GuiMsgBoxIcon icon)
    : RustComponent(window), mBackground(window), mGrid(window, Vector2i(1, 1))
{
	show("message " + text + "|" + name1 + "|" + std::to_string(icon));
}

GuiMsgBox::GuiMsgBox(Window* window, const std::string& text, const std::string& name1, const std::function<void()>& func1, const std::string& name2, const std::function<void()>& /*func2*/, GuiMsgBoxIcon icon)
    : GuiMsgBox(window, text, name1 + "|" + name2, func1, icon)
{
}

GuiMsgBox::GuiMsgBox(Window* window, const std::string& text, const std::string& name1, const std::function<void()>& func1, const std::string& name2, const std::function<void()>& /*func2*/, const std::string& name3, const std::function<void()>& /*func3*/, GuiMsgBoxIcon icon)
    : GuiMsgBox(window, text, name1 + "|" + name2 + "|" + name3, func1, icon)
{
}

bool GuiMsgBox::input(InputConfig* /*config*/, Input /*input*/)
{
	return false;
}

void GuiMsgBox::onSizeChanged() {}

std::vector<HelpPrompt> GuiMsgBox::getHelpPrompts()
{
	return {};
}

namespace
{
	void writeFile(const fs::path& path, const std::string& content)
	{
		fs::create_directories(path.parent_path());
		std::ofstream(path, std::ios::binary) << content;
		fs::last_write_time(path, std::chrono::file_clock::from_sys(std::chrono::sys_seconds(std::chrono::seconds(1700000000))));
	}

	// The answers only depend on the request and on how many times it was made
	class Web
	{
	  public:
		// Some errors of a site stop everything. With several games at the same time, what was done before one of them
		// would change at each run: then there are no such errors
		std::atomic<bool> hasOneThread{ true };

		bool start(int port)
		{
			const auto give = [this](const httplib::Request& request, httplib::Response& answer)
			{ this->give(request, answer); };
			mServer.Get(".*", give);
			mServer.Post(".*", give);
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
		void give(const httplib::Request& request, httplib::Response& answer) const
		{
			// /times/site/page
			const size_t site = request.target.find('/', 1) + 1;
			const size_t page = std::min(request.target.find('/', site), request.target.size());
			const int times = std::atoi(request.target.c_str() + 1);
			ScraperSites::Reply reply = ScraperSites::answer(story, request.target.substr(site, page - site), request.target.substr(page), request.body, times);
			const bool stops = reply.status >= 400 && reply.status < 500 && reply.status != 404 && reply.status != 429;
			if (!hasOneThread && stops)
				reply.status = 404;
			if (hasOneThread)
				reply.body = std::regex_replace(reply.body, std::regex("<maxthreads>\\d+"), "<maxthreads>1");
			answer.status = reply.status;
			if (!reply.retryAfter.empty())
				answer.set_header("Retry-After", reply.retryAfter);
			answer.set_content(reply.body, reply.type.c_str());
		}

		httplib::Server mServer;
	};

	Web web;
	Window* window = nullptr;   // without a renderer

	struct Folder
	{
		const char* name;
		const char* platforms;
		std::vector<std::string> extensions;
		std::vector<std::string> games;
	};

	// The names that the sites also give: see scraper_sites.h
	const std::vector<Folder> FOLDERS = {
		{ "snes", "snes", { ".sfc", ".zip", ".SFC" }, { "Super Mario World (USA)", "Zelda - A Link to the Past (Europe) (Rev 1)", "Pok\xC3\xA9mon [!]", "F-Zero", "A & B's \"Game\"", "Chrono_Trigger (Japan)" } },
		{ "megadrive", "megadrive,genesis", { ".md", ".zip" }, { "Sonic The Hedgehog 2 (World)", "Streets of Rage", "Zelda", "100% Game #1" } },
		{ "psx", "psx", { ".cue", ".m3u", ".chd" }, { "Final Fantasy VII (Disc 1)", "Crash Bandicoot", "Tekken 3 (USA)", "Zelda" } },
		{ "mame", "arcade", { ".zip", ".7z" }, { "sf2", "mslug", "pacman", "zelda" } },
		{ "neogeo", "neogeo,arcade", { ".zip" }, { "kof98", "mslug2" } },
		{ "steam", "pc", { ".steam", ".url", ".desktop", ".sh", ".exe" }, { "620", "Portal 2", "Half-Life", "1245620", "Elden Ring" } },
		{ "moonlight", "moonlight", { ".moonlight" }, { "Portal", "Zelda" } },
		{ "strange", "ignore", { ".rom" }, { "Nothing" } },
		{ "none", "", { ".rom" }, { "Something" } },
	};

	std::string escaped(const std::string& text)
	{
		std::string result;
		for (const char c : text)
			result += c == '&' ? "&amp;" : c == '<' ? "&lt;"
			    : c == '"'                          ? "&quot;"
			                                        : std::string(1, c);
		return result;
	}

	std::string contentOf(const std::string& system)
	{
		if (system != "steam")
			return std::string(1 + below(300), static_cast<char>('a' + below(26)));
		return pick({ "[InternetShortcut]\r\nURL=steam://rungameid/620\r\n", "[Desktop Entry]\nExec=steam steam://rungameid/1245620\n", "#!/bin/sh\nsteam -applaunch 70\n", "steam://rungameid/13835058055282163712", "70", "" });
	}

	// The games, and for some of them what was known before, with pictures that are there or not
	void writeSystems()
	{
		std::string systems = "<?xml version=\"1.0\"?>\n<systemList>\n";
		for (const Folder& folder : FOLDERS)
		{
			const fs::path path = home / "roms" / folder.name;
			std::string extensions;
			for (const std::string& extension : folder.extensions)
				extensions += extension + " ";
			systems += std::string("<system><name>") + folder.name + "</name><fullname>System " + folder.name + "</fullname><path>" + path.string() + "</path><extension>" + extensions + "</extension><command>true</command><platform>" + folder.platforms + "</platform><theme>" + folder.name + "</theme></system>\n";

			std::string known = "<?xml version=\"1.0\"?>\n<gameList>\n";
			for (const std::string& name : folder.games)
			{
				if (oneIn(5) && folder.games.size() > 2)
					continue;
				const std::string file = name + folder.extensions[below(folder.extensions.size())];
				writeFile(path / file, contentOf(folder.name));
				if (oneIn(2))
					continue;
				known += "<game><path>./" + escaped(file) + "</path><name>" + escaped(oneIn(2) ? name : "A name") + "</name>";
				for (const char* media : { "image", "thumbnail", "marquee", "video", "fanart", "manual" })
					if (oneIn(4))
					{
						const std::string picture = std::string("images/") + name + "-" + media + ".png";
						known += std::string("<") + media + ">./" + escaped(picture) + "</" + media + ">";
						if (oneIn(2))
							writeFile(path / picture, "a picture from before");
					}
				known += oneIn(3) ? "<md5>0123456789ABCDEF0123456789ABCDEF</md5>" : "";
				known += oneIn(3) ? "<crc32>0011AAFF</crc32>" : "";
				known += oneIn(4) ? "<favorite>true</favorite><playcount>3</playcount><rating>0.5</rating>" : "";
				known += oneIn(4) ? "<desc>What was known</desc><lang>fr</lang><region>eu</region><genre>Action</genre>" : "";
				known += "</game>\n";
			}
			writeFile(path / "gamelist.xml", known + "</gameList>\n");
		}
		writeFile(fs::path(Paths::getConfigPath()) / "es_systems.cfg", systems + "</systemList>\n");
	}

	void chooseSettings()
	{
		Settings& settings = *Settings::getInstance();
		for (const char* name : { "ScrapeVideos", "ScrapeFanart", "ScrapeBoxBack", "ScrapeManual", "ScrapeMap", "ScrapeTitleShot", "ScrapeBezel", "ScrapeRatings", "ScrapePadToKey", "ScrapeShortTitle", "ScrapeOverWrite", "SteamGridDBPreferred" })
			settings.setBool(name, !oneIn(3));
		settings.setString("ScrapperImageSrc", pick({ "ss", "sstitle", "mixrbv1", "mixrbv2", "mixrbv", "box-2D", "box-3D", "wheel", "fanart", "marquee", "", "nothing" }));
		settings.setString("ScrapperThumbSrc", pick({ "box-2D", "box-3D", "ss", "sstitle", "mixrbv2", "", "fanart" }));
		settings.setString("ScrapperLogoSrc", pick({ "wheel", "wheel-hd", "marquee", "", "ss" }));
		settings.setString("ScraperRegion", pick({ "", "eu", "us", "jp", "fr", "wor", "xx" }));
		settings.setInt("ScraperResizeWidth", static_cast<int>(below(4)) * 60);
		settings.setInt("ScraperResizeHeight", static_cast<int>(below(3)) * 80);
		const bool hasKeys = !oneIn(4);
		const auto key = [&settings, hasKeys](const char* name, const char* value)
		{ settings.setString(name, hasKeys || oneIn(3) ? value : ""); };
		key("ScreenScraperUser", "a player");
		key("ScreenScraperPass", "pass&word");
		settings.setString("ScreenScraperDevID", oneIn(4) ? "my id" : "");
		settings.setString("ScreenScraperDevPassword", oneIn(2) ? "my+word" : "");
		settings.setString("GamesDBAPIKey", oneIn(4) ? "my key" : "");
		settings.setString("HfsDBUser", oneIn(4) ? "me" : "");
		settings.setString("HfsDBPassword", oneIn(2) ? "\"word\"" : "");
		key("IGDBClientID", "client");
		key("IGDBSecret", "a/secret");
		key("SteamGridDBAPIKey", "grid-key");
		web.hasOneThread = oneIn(2);
		later += static_cast<time_t>(below(3)) * 1200;   // a token is asked again after half an hour
	}

	std::vector<FileData*> gamesOf(SystemData* system)
	{
		std::vector<FileData*> games = system->getRootFolder()->getFilesRecursive(GAME);
		std::sort(games.begin(), games.end(), [](FileData* a, FileData* b)
		    { return a->getPath() < b->getPath(); });
		return games;
	}

	std::vector<SystemData*> systems()
	{
		std::vector<SystemData*> list;
		for (SystemData* system : SystemData::sSystemVector)
			if (system->isGameSystem() && !system->isCollection() && system->getRootFolder() != nullptr)
				list.push_back(system);
		return list;
	}

	std::string textOf(MetaDataList& data)
	{
		std::string text;
		for (const auto& field : MetaDataList::getMDD())
			if (!data.get(field.id).empty())
				text += "|" + field.key + "=" + data.get(field.id);
		for (const auto& [name, scraper] : Scraper::scrapers)
			if (data.getScrapeDate(name) != 0)
				text += "|by " + name;
		return text;
	}

	void describe(FileData* game)
	{
		MetaDataList& data = game->getMetadata();
		say("game " + game->getPath() + (data.wasChanged() ? "|changed" : "") + textOf(data));
	}

	void describe(ScraperSearchResult result)
	{
		say("  result " + result.scraper + "|" + result.keptName + (result.hasMedia() ? "|medias" : "") + textOf(result.mdl));
		for (const auto& [id, item] : result.urls)
			say("    media " + std::to_string(static_cast<int>(id)) + " " + item.url + "|" + item.format);
		if (!result.p2k.empty())
			say("    p2k " + result.p2k);
	}

	void describeScrapers()
	{
		for (const std::string& name : Scraper::getScraperList())
		{
			Scraper* scraper = Scraper::getScraper(name);
			std::string text = "scraper " + name + "|" + Scraper::getScraperName(scraper) + "|";
			for (const auto media : scraper->getSupportedMedias())
				text += std::to_string(media) + ",";
			for (int media = 0; media < 24; ++media)
				text += scraper->isMediaSupported(static_cast<Scraper::ScraperMediaSource>(media)) ? "+" : "-";
			for (SystemData* system : systems())
				text += scraper->isSupportedPlatform(system) ? "|" + system->getName() : "";
			say(text);
			for (SystemData* system : systems())
				for (FileData* game : gamesOf(system))
					if (scraper->hasMissingMedia(game) || scraper->hasAnyMedia(game))
						say("  " + game->getPath() + (scraper->hasMissingMedia(game) ? " misses" : "") + (scraper->hasAnyMedia(game) ? " has" : ""));
		}
		for (const char* name : { "", "ScreenScraper", "Nothing" })
		{
			Settings::getInstance()->setString("Scraper", name);
			say(std::string("chosen \"") + name + (Scraper::isValidConfiguredScraper() ? "\" valid " : "\" ") + Scraper::getScraperName(Scraper::getScraper()));
		}
		say("keys " + ScraperKeys::screenScraperDevLogin() + "|" + ScraperKeys::gamesDBAPIKey() + "|" + ScraperKeys::hfsDBLogin() + "|" + ScraperKeys::cheevosLogin());
	}

	void finish(AsyncHandle& handle)
	{
		while (handle.status() == ASYNC_IN_PROGRESS)
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	std::string stateOf(AsyncHandle& handle)
	{
		return std::to_string(handle.status()) + "|" + std::to_string(handle.getErrorCode()) + "|" + handle.getStatusString();
	}

	// What GuiGameScraper does
	void search(const std::string& name, SystemData* system, FileData* game)
	{
		ScraperSearchParams params;
		params.system = system;
		params.game = game;
		params.isManualScrape = !oneIn(3);
		params.overWriteMedias = !oneIn(4);
		if (oneIn(2))
			params.nameOverride = pick({ "Zelda", "Super Mario", "portal 2", "\xC3\xA9t\xC3\xA9 & co", "nothing like this", "  F-Zero  ", "620" });
		const std::string step = "search " + name;
		say(step + " " + params.getGameName() + "|" + params.nameOverride + (params.isManualScrape ? "|by hand" : "") + (params.overWriteMedias ? "" : "|keeps medias"));
		try
		{
			const auto handle = Scraper::getScraper(name)->search(params);
			finish(*handle);
			say("  " + stateOf(*handle));
			std::vector<ScraperSearchResult> results = handle->getResults();
			for (const ScraperSearchResult& result : results)
				describe(result);
			requests.describe(step);
			if (!results.empty())
			{
				const auto medias = results[below(results.size())].resolveMetaDataAssets(params);
				finish(*medias);
				say("  medias " + stateOf(*medias) + "|" + medias->getCurrentItem());
				describe(medias->getResult());
			}
		}
		catch (const std::exception& error)
		{
			say(std::string("  refused ") + error.what());
		}
		describe(game);
		requests.describe(step + " medias");
	}

	void searchEverywhere()
	{
		for (const std::string& name : Scraper::getScraperList())
			for (SystemData* system : systems())
			{
				if (!Scraper::getScraper(name)->isSupportedPlatform(system))
					continue;
				const std::vector<FileData*> games = gamesOf(system);
				for (size_t i = below(3); i > 0 && !games.empty(); --i)
					search(name, system, games[below(games.size())]);
			}
	}

	void updateWindow()
	{
		for (int i = 0; i < 3; ++i)   // what was done in the thread gives other things to do
			window->update(20);
		while (GuiComponent* gui = window->peekGui())
		{
			window->removeGui(gui);
			delete gui;
		}
	}

	// A whole list in the background, as GuiScraperStart does
	void scrape(const std::string& name)
	{
		Settings::getInstance()->setString("Scraper", name);
		std::string error;
		const std::string step = "scrape " + name;
		const bool isWatched = web.hasOneThread;
		const int threads = Scraper::getScraper()->getThreadCount(error);
		say(step + "|threads " + std::to_string(threads) + "|" + error);
		web.hasOneThread = isWatched && threads <= 1;   // a site can have its own number

		std::queue<ScraperSearchParams> searches;
		const bool overWriteMedias = !oneIn(3);
		for (SystemData* system : systems())
			if (oneIn(2) && (oneIn(8) || Scraper::getScraper()->isSupportedPlatform(system)))
				for (FileData* game : gamesOf(system))
				{
					ScraperSearchParams params;
					params.system = system;
					params.game = game;
					params.overWriteMedias = overWriteMedias;
					say("  " + params.getGameName());
					searches.push(params);
				}
		if (searches.empty())
		{
			web.hasOneThread = isWatched;
			return;
		}
		ThreadedScraper::start(window, searches);
		while (ThreadedScraper::isRunning())
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		web.hasOneThread = isWatched;
		updateWindow();
		describeShown(step);
		requests.describe(step);
		for (SystemData* system : systems())
			for (FileData* game : gamesOf(system))
				describe(game);
	}

	void saveGamelists()
	{
		for (SystemData* system : systems())
			updateGamelist(system);
	}
}   // namespace

// scraper_scenario <folder> <number of the story> <port of the sites>
int main(int argc, char* argv[])
{
	if (argc != 4)
		return 2;
	std::signal(SIGPIPE, SIG_IGN);
	home = argv[1];
	story = std::strtoull(argv[2], nullptr, 10);
	generator.seed(story);
	server = std::string("http://127.0.0.1:") + argv[3];
	report.open(home / "report.txt");

	Paths::createUserDirectories();
	SystemConf::getInstance()->set("system.language", pick({ "fr_FR", "en_US", "de_DE", "ja_JP", "pt_BR", "zh_CN", "" }));
	Settings::getInstance()->setString("LogLevel", "debug");
	Settings::getInstance()->setBool("ThreadedLoading", false);
	Log::init();
	writeSystems();
	MetaDataList::initMetadata();
	Genres::init();
	window = new Window();
	CollectionSystemManager::init(window);
	ViewController::init(window);
	if (!web.start(std::atoi(argv[3])))
		return 3;
	say(std::string("load ") + (SystemData::loadConfig(nullptr) ? "done" : "failed"));

	for (int step = 0; step < 3; ++step)
	{
		chooseSettings();
		describeScrapers();
		searchEverywhere();
		const std::vector<std::string> names = Scraper::getScraperList();
		for (const std::string& name : names)
			if (oneIn(2))
				scrape(name);
		saveGamelists();
	}

	Settings::getInstance()->saveFile();
	Log::close();
	report.close();
	std::_Exit(0);   // the server still runs, and what is left of ES needs its window
}
