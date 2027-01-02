// Compares the requests of the scrapers with the C++ code that they replaced (reference/), on made-up answers of the
// sites. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "Settings.h"
#include "reference/OldScraperRequests.h"
#include "utils/RustText.h"

#include <SDL3/SDL_timer.h>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = false;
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
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	template <typename T>
	const T& pick(const std::vector<T>& list)
	{
		return list[generator() % list.size()];
	}

	void check(const std::string& mine, const std::string& old, const std::string& what)
	{
		if (mine != old && ++failures <= 10)
			std::fprintf(stderr, "FAILED %s\n--- Rust\n%s\n--- C++\n%s\n", what.c_str(), mine.c_str(), old.c_str());
	}

	struct Answer
	{
		int status;
		int looks;   // how many times it is not ready
		std::string retryAfter;
		std::string type;
		std::string text;
	};

	// The answers of the sites, one for each request, and what was asked
	std::vector<Answer> answers;
	size_t sent = 0;
	std::string told;
	Uint64 now = 0;

	Answer& current()
	{
		return answers[(sent - 1) % answers.size()];
	}
}   // namespace

extern "C" Uint64 SDL_GetTicks(void)
{
	return now;
}

HttpReq::HttpReq(const std::string& url, HttpReqOptions* options)
    : mUrl(url)
{
	++sent;
	told += "asks " + url + " > " + options->outputFilename;
	for (const auto& header : options->customHeaders)
		told += " [" + header + "]";
	told += "\n";
}

HttpReq::Status HttpReq::status()
{
	return current().looks > 0 ? REQ_IN_PROGRESS : static_cast<Status>(current().status);
}

std::string HttpReq::getErrorMsg()
{
	return current().text;
}
std::string HttpReq::getContent()
{
	return current().text;
}
int HttpReq::getPercent()
{
	return 40 + current().looks;
}

std::string HttpReq::getResponseHeader(const std::string& header)
{
	return header == "Retry-After" ? current().retryAfter : current().type;
}

void HttpReq::Close::operator()(EsHttpRequest*) const {}

bool resizeImage(const std::string& path, int maxWidth, int maxHeight)
{
	told += "resizes " + path + " " + std::to_string(maxWidth) + "x" + std::to_string(maxHeight) + "\n";
	return true;
}

namespace
{
	// What a site of its own does with the answers
	template <typename Base>
	class Request : public Base
	{
	  public:
		Request(std::vector<ScraperSearchResult>& results, const std::string& url, HttpReqOptions* options, bool isManual, bool hasOther404, int more)
		    : Base(results, url, options, isManual), mHasOther404(hasOther404), mMore(more)
		{
		}

		bool isNotFound(HttpReq::Status status) override
		{
			return (mHasOther404 && status == HttpReq::REQ_400_BADREQUEST) || Base::isNotFound(status);
		}

	  protected:
		bool process(const std::string& response, std::vector<ScraperSearchResult>&) override
		{
			told += "reads " + response + " + " + this->getDependencyResponse("more0") + " + " + this->getDependencyResponse("more1") + " of " + this->mUrl + "\n";
			if (response == "wrong")
				this->setError("not readable");
			return true;
		}

		void preProcess(const std::string& response) override
		{
			told += "looks at " + response + "\n";
			for (int i = 0; i < mMore; ++i)
				this->addDependency("more" + std::to_string(i), "https://site/more" + std::to_string(i));
		}

	  private:
		bool mHasOther404;
		int mMore;
	};

	// The same moments for both codes
	std::string follow(AsyncHandle& handle, const std::vector<int>& delays)
	{
		for (int delay : delays)
		{
			now += delay;
			const AsyncHandleStatus status = handle.status();
			told += std::to_string(status) + " " + std::to_string(handle.getErrorCode()) + " " + handle.getStatusString() + " " + std::to_string(handle.getPercent()) + "\n";
			if (current().looks > 0)
				--current().looks;
		}
		return told;
	}

	void start(const std::vector<Answer>& list)
	{
		answers = list;
		sent = 0;
		now = 1;
		told.clear();
	}

	std::vector<Answer> randomAnswers()
	{
		std::vector<Answer> list;
		for (int i = 1 + below(8); i > 0; --i)
		{
			list.push_back({ pick<int>({ 200, 200, 200, 429, 429, 429, 429, 404, 3, 4, 400, 401, 423, 426, 430, 431, 500, 0 }), below(3),
			    pick<std::string>({ "", "", "0", "1", "2", "3", "60", "soon", "-1", "Wed, 21 Oct 2026 07:28:00 GMT" }),
			    pick<std::string>({ "", "image/png", "image/jpeg", "image/jpg", "IMAGE/PNG", "image/svg+xml; charset=utf-8", " image/webp ;q", "video/mp4", "video/quicktime", "video/x-matroska", "text/html", "image/", ";" }),
			    pick<std::string>({ "", "wrong", "an answer", "<html><b>Too</b> many<br>requests", "\xC3\xA9t\xC3\xA9" }) });
		}
		return list;
	}

	std::vector<int> randomDelays()
	{
		std::vector<int> delays;
		for (int i = 10 + below(30); i > 0; --i)
			delays.push_back(pick<int>({ 0, 1, 16, 999, 1000, 1001, 2001, 14999, 15000, 15001, 60001 }));
		return delays;
	}

	void compareRequests()
	{
		const auto list = randomAnswers();
		const auto delays = randomDelays();
		const bool isManual = below(2) == 0;
		const bool hasOther404 = below(2) == 0;
		const int more = below(3);
		HttpReqOptions options;
		options.customHeaders = { "Accept: json" };
		HttpReqOptions* given = below(2) == 0 ? &options : nullptr;

		std::vector<ScraperSearchResult> results;
		start(list);
		Request<ScraperHttpRequest> mine(results, "https://site/games", given, isManual, hasOther404, more);
		const std::string text = follow(mine, delays);
		start(list);
		Request<OldScraper::ScraperHttpRequest> old(results, "https://site/games", given, isManual, hasOther404, more);
		check(text, follow(old, delays), isManual ? "one game" : "games");
	}

	// How a media is asked for
	void compareMedias()
	{
		const std::string url = pick<std::string>({ "https://", "http://", "" }) + pick<std::string>({ "www.screenscraper.fr", "neoclone.screenscraper.fr:80", "cdn.site.org", "" }) + pick<std::string>({ "/medias/75/3/", "/medias//", "/", "/api2/mediaJeu.php" }) + pick<std::string>({ "", "a.png", "a.png?x=1&maxwidth=5", "?media=map(wor)&x", "?media=ss(wor)&crc=&x" });
		const std::string path = "/Game" + pick<std::string>({ "-image", "-fanart", "-bezel", "-map", "-video", ".v1-thumb" }) + pick<std::string>({ ".png", ".jpg", ".JPEG", ".jpeg", ".gif", ".bmp", ".mp4", ".svg", ".php", "" });
		const int width = pick<int>({ 0, 0, 400, 640, -1 });
		const int height = pick<int>({ 0, 0, 300, 480, -1 });

		start({ { 404, 0, "", "", "" } });
		OldScraper::ImageDownloadHandle old(url, path, width, height);
		std::string mine = " > " + path;
		using Utils::RustText::view;
		es_scraper_media_request(view(url), view(path), width, height, &mine, [](void* out, EsText address, EsText referer)
		    {
			using Utils::RustText::text;
			auto& line = *static_cast<std::string*>(out);
			line = "asks " + text(address) + line + (referer.length > 0 ? " [" + text(referer) + "]" : "") + "\n"; });
		check(mine, told, url + " in " + path);
	}

	void comparePlaces()
	{
		for (int id = 0; id <= MetaDataIdCount; ++id)
		{
			const EsMediaPlace place = es_scraper_media_place(id);
			using Utils::RustText::text;
			check(text(place.folder) + "/" + text(place.suffix), OldScraper::savePlace(static_cast<MetaDataId>(id)), "place " + std::to_string(id));
			check(text(place.label) + (place.isResized ? " resized" : ""), OldScraper::download(static_cast<MetaDataId>(id)), "download " + std::to_string(id));
		}
	}

	void compareSavePaths()
	{
		const std::string root = pick<std::string>({ "", "/", "/roms", "/roms/", "/a//b" });
		const std::string gamePath = pick<std::string>({ "Game", "Game.zip", "/roms/nes/Game (USA).zip", "a.b.c", "", "/" });
		const MetaDataId id = static_cast<MetaDataId>(below(MetaDataIdCount));
		const std::string extension = pick<std::string>({ "", ".png", "png", ".tar.gz" });
		std::string folder;
		std::string path;
		es_scraper_save_path(Utils::RustText::view(root), Utils::RustText::view(gamePath), id, Utils::RustText::view(extension),
		    &folder, Utils::RustText::append, &path, Utils::RustText::append);
		const std::string old = OldScraper::saveAsPath(root, gamePath, id, extension);
		check(path, old, "save path " + root + " / " + gamePath);
		const std::string place = OldScraper::savePlace(id);
		const std::string oldFolder = root + "/" + place.substr(0, place.find('/')) + "/";
		check(folder, oldFolder, "save folder " + root);
	}

	void compareSizes()
	{
		const int w = below(5000);
		const int h = below(5000);
		int width = below(3) == 0 ? 0 : below(3000);
		int height = below(3) == 0 ? 0 : below(3000);
		int oldWidth = width;
		int oldHeight = height;
		const bool mine = es_scraper_smaller(w, h, &width, &height);
		const bool old = OldScraper::smaller(w, h, oldWidth, oldHeight);
		auto say = [](bool is, int x, int y)
		{ return is ? std::to_string(x) + "x" + std::to_string(y) : "same"; };
		check(say(mine, width, height), say(old, oldWidth, oldHeight), "size " + std::to_string(w) + "x" + std::to_string(h));
	}
}   // namespace

int main()
{
	comparePlaces();
	for (int i = 0; i < 20000; ++i)
	{
		compareRequests();
		compareSizes();
		compareSavePaths();
		if (i % 4 == 0)
			compareMedias();
	}

	if (failures > 0)
		std::fprintf(stderr, "%d differences\n", failures);
	else
		std::puts("All the tests passed");
	return failures == 0 ? 0 : 1;
}
