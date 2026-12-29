// The client of RomM with a real server on this computer. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "Settings.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "services/httplib.h"
#include "utils/FileSystemUtil.h"

#include <SDL3/SDL_timer.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

namespace fs = std::filesystem;

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = true;
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;

std::string Romm::RommConfig::baseUrl() const
{
	return url;
}

// Only written in the log
unsigned long long Utils::FileSystem::getFileSize(const std::string&)
{
	return 0;
}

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

	std::string content(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return { std::istreambuf_iterator<char>(stream), {} };
	}

	void testRequests(httplib::Server& server, Romm::RommClient& client)
	{
		server.Get("/api/me", [](const httplib::Request& request, httplib::Response& answer)
		    { answer.body = request.get_header_value("Authorization") + "|" + request.get_header_value("Accept"); });
		server.Get("/api/refused", [](const httplib::Request&, httplib::Response& answer)
		    {
			answer.status = 403;
			answer.body = R"({"detail":"Not for you"})"; });
		server.Post("/api/json", [](const httplib::Request& request, httplib::Response& answer)
		    { answer.body = request.get_header_value("Content-Type") + "|" + request.body; });

		const Romm::HttpResult me = client.get("/api/me");
		CHECK(me.ok());
		CHECK(me.body == "Bearer a token|application/json");

		const Romm::HttpResult refused = client.get("api/refused");
		CHECK(refused.status == 403);
		CHECK(Romm::errorDetail(refused) == "Not for you");

		CHECK(client.postJson("/api/json", R"({"a":1})").body == R"(application/json|{"a":1})");
		CHECK(client.postJson("/api/json", "").body == "application/json|{}");
	}

	void testForm(httplib::Server& server, Romm::RommClient& client)
	{
		const std::string save("\0a save\r\n--\xFF", 13);
		server.Post("/api/saves", [](const httplib::Request& request, httplib::Response& answer)
		    {
			const auto file = request.get_file_value("saveFile");
			answer.body = file.filename + "|" + request.get_file_value("slot").content + "|" + file.content; });

		Romm::MultipartBody body;
		body.addField("slot", "autosave");
		body.addFile("saveFile", "A \"game\".srm", save);
		const Romm::HttpResult sent = client.postMultipart("/api/saves", body.finish(), body.boundary());
		CHECK(sent.ok());
		CHECK(sent.body == "A _game_.srm|autosave|" + save);
	}

	void testDownloads(httplib::Server& server, Romm::RommClient& client, const fs::path& folder)
	{
		const std::string game(3 << 20, 'g');
		// Its own copy: it can still answer the download that is cancelled when this test is over
		server.Get("/content/a game.zip", [game](const httplib::Request&, httplib::Response& answer)
		    { answer.set_content(game, "application/zip"); });

		long long last = 0;
		auto follow = [&](int, long long bytes)
		{
			CHECK(bytes >= last);
			last = bytes;
		};
		const fs::path file = folder / "a game.zip";
		CHECK(client.download("/content/a game.zip?file_ids=3", file.string(), follow, nullptr).ok());
		CHECK(content(file) == game);
		CHECK(last > 0);

		// A game that is cancelled leaves nothing
		std::atomic<bool> cancel(false);
		const fs::path cancelled = folder / "cancelled.zip";
		const Romm::HttpResult stopped = client.download("/content/a game.zip", cancelled.string(), [&](int, long long)
		    { cancel = true; }, &cancel);
		CHECK(stopped.cancelled);
		CHECK(Romm::errorDetail(stopped) == "cancelled");

		const fs::path missing = folder / "missing.zip";
		CHECK(client.download("/content/missing.zip", missing.string(), nullptr, nullptr).status == 404);
		CHECK(std::distance(fs::directory_iterator(folder), fs::directory_iterator()) == 1);
	}
}   // namespace

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-romm-XXXXXX").string();
	const fs::path home = mkdtemp(pattern.data());
	setenv("XDG_CACHE_HOME", home.c_str(), 1);
	const fs::path folder = home / "files";
	fs::create_directory(folder);

	httplib::Server server;
	server.set_keep_alive_max_count(1);   // stops at once
	const std::string site = "http://127.0.0.1:" + std::to_string(server.bind_to_any_port("127.0.0.1"));
	std::thread thread([&server]
	    { server.listen_after_bind(); });
	while (!server.is_running())
		std::this_thread::sleep_for(std::chrono::milliseconds(5));

	SDL_GetTicks();   // starts the clock, that is 0 on the first call
	SDL_Delay(5);
	Romm::RommClient client(site + "/", "a token", false);
	testRequests(server, client);
	testForm(server, client);
	testDownloads(server, client, folder);

	server.stop();
	thread.join();
	fs::remove_all(home);

	if (failures == 0)
		std::puts("All the tests passed");
	return failures == 0 ? 0 : 1;
}
