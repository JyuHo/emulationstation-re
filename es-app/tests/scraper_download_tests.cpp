// The medias of the scrapers, from a real server on this computer. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "Settings.h"
#include "scrapers/Scraper.h"
#include "services/httplib.h"

#include <SDL3/SDL_timer.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = true;
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;

Log::Log(LogLevel) {}
Log::~Log() = default;
void Log::flush() {}

std::ostringstream& Log::stream()
{
	static thread_local std::ostringstream stream;
	return stream;
}

namespace
{
	int failures = 0;

	void check(int line, bool result, const std::string& text)
	{
		if (!result)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: %s failed\n", __FILE__, line, text.c_str());
		}
	}

#define CHECK(x) check(__LINE__, (x), #x)

	// The name of the file, once it is downloaded
	std::string download(const std::string& url, const fs::path& file)
	{
		ImageDownloadHandle handle(url, file.string(), 0, 0);
		while (handle.status() == ASYNC_IN_PROGRESS)
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		CHECK(handle.status() == ASYNC_DONE);
		check(__LINE__, fs::exists(handle.getImageFileName()), handle.getImageFileName());
		return fs::path(handle.getImageFileName()).filename().string();
	}

	void testNames(httplib::Server& server, const std::string& site, const fs::path& folder)
	{
		const std::vector<std::pair<std::string, std::string>> names = {
			{ "image/png", "a.png" },
			{ "image/jpeg", "a.jpg" },
			{ "Image/JPEG", "a.jpg" },
			{ "image/svg+xml; charset=utf-8", "a.svg" },
			{ "image/webp;q=1", "a.webp" },
			{ "video/quicktime", "a.mov" },
			{ "video/x-matroska", "a.mkv" },
			{ "image/vnd.unknown", "a.png" },
			{ "application/octet-stream", "a.png" },
		};

		size_t index = 0;
		server.Get("/typed", [&](const httplib::Request&, httplib::Response& answer)
		    { answer.set_content("a media", names[index].first.c_str()); });

		for (; index < names.size(); ++index)
		{
			const std::string name = download(site + "/typed", folder / "a.png");
			check(__LINE__, name == names[index].second, names[index].first + " gave " + name);
		}
	}

	// ScreenScraper only gives the medias to its own pages: the second try must say the same as the first
	void testSecondTry(httplib::Server& server, const std::string& site, const fs::path& folder)
	{
		std::vector<std::string> pages;
		server.Get("/screenscraper/medias/75/3/a.png", [&](const httplib::Request& request, httplib::Response& answer)
		    {
			pages.push_back(request.get_header_value("Referer"));
			answer.status = pages.size() == 1 ? 429 : 200;
			answer.set_header("Retry-After", "0");
			answer.body = "a media"; });

		CHECK(download(site + "/screenscraper/medias/75/3/a.png", folder / "b.png") == "b.png");
		CHECK(pages.size() == 2);
		CHECK(pages.front().find("gameid=3") != std::string::npos);
		CHECK(pages.front() == pages.back());
	}
}   // namespace

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-scraper-XXXXXX").string();
	const fs::path home = mkdtemp(pattern.data());
	setenv("XDG_CACHE_HOME", home.c_str(), 1);
	const fs::path folder = home / "files";
	fs::create_directory(folder);

	httplib::Server server;
	const std::string site = "http://127.0.0.1:" + std::to_string(server.bind_to_any_port("127.0.0.1"));
	std::thread thread([&server]
	    { server.listen_after_bind(); });
	while (!server.is_running())
		std::this_thread::sleep_for(std::chrono::milliseconds(5));

	SDL_GetTicks();   // starts the clock, that is 0 on the first call
	SDL_Delay(5);
	testNames(server, site, folder);
	testSecondTry(server, site, folder);

	server.stop();
	thread.join();
	fs::remove_all(home);

	if (failures == 0)
		std::puts("All the tests passed");
	return failures == 0 ? 0 : 1;
}
