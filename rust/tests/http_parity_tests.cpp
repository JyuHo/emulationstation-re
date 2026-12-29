// Compares the web requests with the C++ code they replaced (reference/OldHttpReq.cpp), on a server of this computer
// and made-up answers. Built with -DES_TESTS=ON, run with ctest.

#include "HttpReq.h"
#include "Log.h"
#include "Settings.h"
#include "reference/OldHttpReq.h"
#include "services/httplib.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <mutex>
#include <random>
#include <string>
#include <sys/resource.h>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace
{
	std::mutex logLock;
	std::string logged;
}   // namespace

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = true;
LogLevel Log::mReportingLevel = LogDebug;
bool Log::mEnabled = true;

Log::Log(LogLevel level)
    : mLevel(level)
{
	stream().str("");
}
Log::~Log()
{
	const std::lock_guard<std::mutex> lock(logLock);
	logged += std::to_string(mLevel) + " " + stream().str() + "\n";
}
void Log::flush() {}

std::ostringstream& Log::stream()
{
	static thread_local std::ostringstream stream;
	return stream;
}

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261227);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string joined(size_t most, std::initializer_list<const char*> list)
	{
		std::string result;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			result += pick(list);
		return result;
	}

	const std::string ZIPPED("\x1f\x8b\x08\x00\x00\x00\x00\x00\x00\x03\xcb\x48\xcd\xc9\xc9\x07\x00\x86\xa6\x10\x36\x05\x00\x00\x00", 25);   // "hello"
	const std::string LARGE(48 * 1024 * 1024, 'x');

	// The next answer of the server
	struct Answer
	{
		int status = 200;
		std::string body;
		httplib::Headers headers;
	};
	Answer answer;

	std::string read(const fs::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	// All that ES can know of a request
	struct Result
	{
		int status;
		std::string content;
		std::string error;
		std::string url;
		std::vector<std::string> headers;
		int percent;
		int64_t position;
		std::string file;
		bool isAlone;   // no temporary file is left
		std::string log;

		bool operator==(const Result&) const = default;
	};

	template <typename Request>
	int finish(Request& request)
	{
		while (request.status() == Request::REQ_IN_PROGRESS)
			std::this_thread::sleep_for(std::chrono::microseconds(100));
		return request.status();
	}

	template <typename Request>
	Result ask(const std::string& url, HttpReqOptions options, const fs::path& folder)
	{
		fs::remove_all(folder);
		fs::create_directory(folder);
		if (!options.outputFilename.empty() && fs::path(options.outputFilename).parent_path() == folder)
			std::ofstream(options.outputFilename) << "the old one";
		logged.clear();

		Result result;
		{
			Request request(url, &options);
			result.status = finish(request);
			result.content = request.getContent();
			result.error = request.getErrorMsg();
			result.url = request.getUrl();
			for (const char* name : { "Content-Type", "x-one", "X-TWO", "Location", "content-length", "HTTP/1.1 200 OK", "" })
				result.headers.push_back(request.getResponseHeader(name));
			result.percent = request.getPercent();
			result.position = request.getPosition();
		}
		if (!options.outputFilename.empty())
			result.file = read(options.outputFilename);
		result.isAlone = std::distance(fs::directory_iterator(folder), {}) <= 1;
		result.log = logged;
		return result;
	}

	Result compare(const std::string& url, const HttpReqOptions& options, const fs::path& folder)
	{
		const Result old = ask<OldHttpReq>(url, options, folder);
		Result result = ask<HttpReq>(url, options, folder);
		const std::string text = url + " -> " + std::to_string(answer.status) + " " + answer.body.substr(0, 200);
		CHECK(result.status == old.status, text);
		CHECK(result.content == old.content, text);
		CHECK(result.error == old.error, text + "\n" + result.error + "\n" + old.error);
		CHECK(result.log == old.log, text + "\n" + result.log + "\n" + old.log);
		CHECK(result == old, text);
		return result;
	}

	void setAnswer()
	{
		static const std::vector<int> statuses = { 200, 200, 200, 201, 204, 299, 300, 304, 399, 400, 401, 403, 404, 418, 423, 426, 429, 430, 431, 499, 500, 501, 503, 504, 599 };
		answer = {};
		answer.status = statuses[generator() % statuses.size()];
		if (answer.status != 204 && answer.status != 304)
			answer.body = joined(9, { "<html>", "<body", "<body>", "</body>", ">", "<p>", "</p>", "<br>", "<hr>", "<b>", "</b>", "\r", "\n", " ", "Too many", "requests", "&amp;", "\xC3\xA9", "x < y" });
		if (generator() % 8 == 0)
			answer.body = generator() % 2 == 0 ? ZIPPED : ZIPPED.substr(0, 12);
		for (const char* name : { "x-one", "X-Two", "X-TWO", "Content-Encoding" })
			if (generator() % 3 == 0)
				answer.headers.emplace(name, pick({ "a", "a: b", " spaces ", "gzip", "x-GZip", "br", "" }));
	}

	size_t testAnswers(const std::string& site, const fs::path& folder)
	{
		size_t successes = 0;
		for (int i = 0; i < 1500; ++i)
		{
			setAnswer();
			HttpReqOptions options;
			options.quietErrors = generator() % 2 == 0;
			options.useCookieManager = false;
			if (generator() % 3 == 0)
				options.outputFilename = (folder / "file").string();
			successes += compare(site + "/answer", options, folder).status == HttpReq::REQ_SUCCESS ? 1 : 0;
		}
		return successes;
	}

	void testQuestions(const std::string& site, const fs::path& folder)
	{
		for (const char* content : { "", "a=1&b=2", "{\"a\": \"\xC3\xA9\"}" })
			for (const char* agent : { HTTP_REQ_USERAGENT, "", "EmulationStation" })
				for (const bool isCompressed : { false, true })
				{
					HttpReqOptions options;
					options.dataToPost = content;
					options.userAgent = agent;
					options.acceptCompressed = isCompressed;
					options.customHeaders = { "X-First: one", "X-Second: a: b", "Accept:" };
					const Result result = compare(site + "/question", options, folder);
					CHECK(result.content.find("one,a: b") != std::string::npos, result.content);
				}

		// ES sends back the cookies of the server, when a request has ended
		HttpReqOptions options;
		HttpReq::resetCookies();
		CHECK(finish(*std::make_unique<HttpReq>(site + "/cookie")) == 200, "cookie");
		CHECK(compare(site + "/question", options, folder).content.find("taste=good") != std::string::npos, "cookie");
		HttpReq::resetCookies();
		CHECK(compare(site + "/question", options, folder).content.find("taste") == std::string::npos, "cookie");

		CHECK(compare(site + "/jump?2", options, folder).status == 200, "jump");
		CHECK(compare(site + "/jump?3", options, folder).status == HttpReq::REQ_IO_ERROR, "jump");
	}

	void testFailures(const std::string& site, const fs::path& folder)
	{
		HttpReqOptions options;
		for (const char* url : { "", "https://", "nothing://here", "http://127.0.0.1:1/x", "https://not a host/", "file:///etc/hostname/none" })
			CHECK(compare(url, options, folder).status == HttpReq::REQ_IO_ERROR, url);

		answer = { 200, std::string(300000, 'x'), {} };
		options.outputFilename = "/dev/null/file";
		CHECK(compare(site + "/answer", options, folder).status == HttpReq::REQ_IO_ERROR, "no folder");

		// a limit on the size of the files stops the download in the middle, as a full disk does
		rlimit usual{};
		getrlimit(RLIMIT_FSIZE, &usual);
		const rlimit small{ .rlim_cur = 50000, .rlim_max = usual.rlim_max };
		auto* const handler = std::signal(SIGXFSZ, SIG_IGN);
		setrlimit(RLIMIT_FSIZE, &small);
		options.outputFilename = (folder / "file").string();
		const Result full = compare(site + "/answer", options, folder);
		setrlimit(RLIMIT_FSIZE, &usual);
		std::signal(SIGXFSZ, handler);
		CHECK(full.status == HttpReq::REQ_FILESTREAM_ERROR && full.file == "the old one", full.error);
	}

	void testEncoding()
	{
		for (int i = 0; i < 2000; ++i)
		{
			std::string text(generator() % 12, ' ');
			for (char& c : text)
				c = static_cast<char>(generator());
			CHECK(HttpReq::urlEncode(text) == OldHttpReq::urlEncode(text), text);
		}
	}

	// Several threads of ES make requests, that all move when one of them asks
	void testThreads(const std::string& site)
	{
		std::atomic<int> right = 0;
		std::vector<std::thread> threads;
		for (int thread = 0; thread < 6; ++thread)
			threads.emplace_back([&site, &right, thread]
			    {
				for (int i = 0; i < 60; ++i)
				{
					const std::string number = std::to_string(thread * 1000 + i);
					HttpReqOptions options;
					options.useCookieManager = false;
					options.dataToPost = number;
					HttpReq stopped(site + "/question", &options);
					HttpReq request(site + "/question", &options);
					if (i % 3 == 0)
						stopped.status();   // then it is freed before its end
					if (finish(request) == 200 && request.getContent().ends_with("," + number))
						++right;
				} });
		for (std::thread& thread : threads)
			thread.join();
		CHECK(right == 360, std::to_string(right));
	}

	template <typename Request>
	double timeOf(const std::string& site, const fs::path& folder)
	{
		HttpReqOptions options((folder / "large").string());
		options.useCookieManager = false;
		const auto start = std::chrono::steady_clock::now();
		int percent = -1;
		{
			Request request(site + "/large", &options);
			while (request.status() == Request::REQ_IN_PROGRESS)
			{
				CHECK(request.getPercent() >= percent && request.getPercent() <= 100, "percent");
				percent = request.getPercent();
			}
			CHECK(request.getPosition() == static_cast<int64_t>(LARGE.size()) && request.getPercent() == 100, "large");
		}
		const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
		CHECK(read(folder / "large") == LARGE, "large");
		return time.count();
	}

	void addAnswers(httplib::Server& server)
	{
		server.Get("/answer", [](const httplib::Request&, httplib::Response& response)
		    {
			response.status = answer.status;
			response.headers = answer.headers;
			response.body = answer.body; });
		const auto question = [](const httplib::Request& request, httplib::Response& response)
		{
			for (const char* name : { "X-First", "X-Second", "User-Agent", "Accept", "Accept-Encoding", "Cookie", "Content-Type" })
				response.body += request.get_header_value(name) + ",";
			response.body += request.method + "," + request.body;
		};
		server.Get("/question", question);
		server.Post("/question", question);
		server.Get("/cookie", [](const httplib::Request&, httplib::Response& response)
		    { response.set_header("Set-Cookie", "taste=good; Max-Age=3600; Path=/"); });
		server.Get("/jump", [](const httplib::Request& request, httplib::Response& response)
		    {
			const int count = std::atoi(request.params.begin()->first.c_str());
			response.body = "arrived";
			response.set_header("x-one", std::to_string(count));
			if (count > 0)
				response.set_redirect(("/jump?" + std::to_string(count - 1)).c_str()); });
		server.Get("/large", [](const httplib::Request&, httplib::Response& response)
		    { response.body = LARGE; });
	}
}   // namespace

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-http-parity-XXXXXX").string();
	const fs::path home = mkdtemp(pattern.data());
	setenv("XDG_CACHE_HOME", home.c_str(), 1);
	const fs::path folder = home / "files";

	httplib::Server server;
	server.set_keep_alive_max_count(1);   // else each answer waits 40 ms
	addAnswers(server);
	const std::string site = "http://127.0.0.1:" + std::to_string(server.bind_to_any_port("127.0.0.1"));
	std::thread thread([&server]
	    { server.listen_after_bind(); });
	while (!server.is_running())
		std::this_thread::yield();

	const size_t successes = testAnswers(site, folder);
	std::printf("%zu answers accepted\n", successes);
	CHECK(successes > 200, "");
	testQuestions(site, folder);
	testFailures(site, folder);
	testEncoding();
	testThreads(site);
	const double old = timeOf<OldHttpReq>(site, folder);
	std::printf("48 MB: %.0f ms, %.0f ms before\n", timeOf<HttpReq>(site, folder), old);

	server.stop();
	thread.join();
	fs::remove_all(home);

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
