// HttpReq against a real server on this computer. Built with -DES_TESTS=ON, run with ctest.

#include "HttpReq.h"
#include "Log.h"
#include "Settings.h"
#include "services/httplib.h"
#include "utils/FileSystemUtil.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

namespace fs = std::filesystem;

// What the tested code needs from the rest of ES
bool Settings::_ClockMode12 = false;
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

	void check(int line, bool result, const char* text)
	{
		if (!result)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, line, text);
		}
	}

#define CHECK(x) check(__LINE__, (x), #x)

	std::string read(const fs::path& path)
	{
		std::ifstream file(path);
		return { std::istreambuf_iterator<char>(file), {} };
	}

	void addAnswers(httplib::Server& server)
	{
		// Names in lower case, as all the servers in HTTP/2
		server.Get("/picture", [](const httplib::Request&, httplib::Response& answer)
		    {
			answer.set_header("content-type", "image/jpeg");
			answer.body = "a picture"; });
		server.Get("/busy", [](const httplib::Request&, httplib::Response& answer)
		    {
			answer.status = 429;
			answer.set_header("retry-after", "7");
			answer.body = "<html><body>Too <b>many</b><br>requests</body></html>"; });
		server.Get("/missing", [](const httplib::Request&, httplib::Response& answer)
		    {
			answer.status = 404;
			answer.body = "nothing here"; });
		server.Post("/said", [](const httplib::Request& request, httplib::Response& answer)
		    { answer.body = request.get_header_value("X-First") + "," + request.get_header_value("X-Second") + "," + request.body; });
	}

	void testAnswers(const std::string& site)
	{
		HttpReq picture(site + "/picture");
		CHECK(picture.wait());
		CHECK(picture.getContent() == "a picture");
		CHECK(picture.getResponseHeader("Content-Type") == "image/jpeg");
		CHECK(picture.getResponseHeader("content-type") == "image/jpeg");
		CHECK(picture.getResponseHeader("Retry-After").empty());

		HttpReq busy(site + "/busy");
		CHECK(!busy.wait());
		CHECK(busy.status() == HttpReq::REQ_429_TOOMANYREQUESTS);
		CHECK(busy.getResponseHeader("Retry-After") == "7");
		CHECK(busy.getErrorMsg().find("requests") != std::string::npos);

		HttpReqOptions options;
		options.customHeaders = { "X-First: one", "X-Second: two" };
		options.dataToPost = "three";
		HttpReq said(site + "/said", &options);
		CHECK(said.wait());
		CHECK(said.getContent() == "one,two,three");
	}

	void testFiles(const std::string& site, const fs::path& folder)
	{
		const fs::path file = folder / "picture.png";
		std::ofstream(file) << "the old one";

		{
			HttpReq missing(site + "/missing", file.string());
			CHECK(!missing.wait());
			CHECK(missing.status() == HttpReq::REQ_404_NOTFOUND);
		}
		CHECK(read(file) == "the old one");

		{
			HttpReq stopped(site + "/picture", file.string());
		}
		CHECK(read(file) == "the old one");

		HttpReq picture(site + "/picture", file.string());
		CHECK(picture.wait());
		CHECK(read(file) == "a picture");
		CHECK(Utils::FileSystem::exists(file.string()));
		CHECK(std::distance(fs::directory_iterator(folder), {}) == 1);   // no temporary file is left
	}
}   // namespace

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-http-XXXXXX").string();
	const fs::path home = mkdtemp(pattern.data());
	setenv("XDG_CACHE_HOME", home.c_str(), 1);
	const fs::path folder = home / "files";
	fs::create_directory(folder);

	httplib::Server server;
	addAnswers(server);
	const std::string site = "http://127.0.0.1:" + std::to_string(server.bind_to_any_port("127.0.0.1"));
	std::thread thread([&server]
	    { server.listen_after_bind(); });
	while (!server.is_running())
		std::this_thread::yield();

	testAnswers(site);
	testFiles(site, folder);

	server.stop();
	thread.join();
	fs::remove_all(home);

	if (failures == 0)
		std::puts("All the tests passed");
	return failures == 0 ? 0 : 1;
}
