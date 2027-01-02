// Compares the client of RomM and the pairing with the C++ code that they replaced (reference/): both talk to the same
// server, on this computer, that gives made-up answers. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "reference/OldRommClient.h"
#include "romm/RommAuth.h"
#include "romm/RommClient.h"
#include "romm/RommHost.h"
#include "services/httplib.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

// What the tested code needs from the rest of ES
bool Settings::_UseFileCache = false;
LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;

Log::Log(LogLevel) {}
Log::~Log() = default;
void Log::flush() {}
SystemConf* SystemConf::getInstance() { return nullptr; }
bool SystemConf::set(const std::string&, const std::string&) { return false; }
const char* esProgramVersionString() { return "4.0.0"; }
unsigned long long Utils::FileSystem::getFileSize(const std::string&) { return 0; }   // for the log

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
		std::string text;
	};

	// The answers of the server, one for each request, and what was asked
	std::mutex mutex;
	std::vector<Answer> answers;
	size_t sent = 0;
	std::string told;

	void answer(const httplib::Request& request, httplib::Response& response)
	{
		std::unique_lock<std::mutex> lock(mutex);
		const Answer& given = answers[sent++ % answers.size()];
		response.status = given.status;
		response.body = given.text;
		told += request.method + " " + request.target;
		for (const char* name : { "Accept", "Accept-Encoding", "Authorization", "Content-Type", "Cookie", "User-Agent" })
			for (size_t i = 0; i < request.get_header_value_count(name); ++i)
				told += std::string(" [") + name + ": " + request.get_header_value(name, i) + "]";
		told += " " + request.body + "\n";
	}

	fs::path home;
	std::string site;
	const std::string closed = "127.0.0.1:1";   // where nothing answers

	std::string content(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return { std::istreambuf_iterator<char>(stream), {} };
	}

	// What is on the disk, then nothing is there any more
	std::string files()
	{
		std::string text;
		for (const char* name : { "credentials.json", "a file" })
		{
			if (fs::exists(home / name))
				text += std::string(name) + ": " + content(home / name) + "\n";
			fs::remove(home / name);
		}
		if (!fs::is_empty(home))
			text += "other files\n";
		return text;
	}

	std::string yes(bool is)
	{
		return is ? "yes " : "no ";
	}
}   // namespace

namespace
{
	void give(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void setting(EsText, void*, EsAppend) {}
	void folder(void* out, EsAppend append) { give(home.string(), out, append); }
	void deviceName(void* out, EsAppend append) { give(OldRomm::getDeviceName(), out, append); }
	void version(void* out, EsAppend append) { give("4.0.0", out, append); }
}   // namespace

const EsRommHost* Romm::host()
{
	static const EsRommHost host{ [](uint8_t, EsText) {}, setting, [](EsText)
		{ return false; },
		folder, deviceName, version, []
		{ return false; } };
	return &host;
}

// Random in ES
std::string OldRomm::newClientDeviceId() { return "a-new-device"; }
std::string OldRomm::getDeviceName() { return "my \"PC\"\n\xC3\xA9"; }

namespace
{
	std::string text()
	{
		return pick<std::string>({ "", "a", "authorization_pending", "slow_down", "access_denied", "expired_token", "\xC3\xA9t\xC3\xA9 \\\"", "zero\\u0000end", "/pair?code=A B", "pair", "https://other.org/x" });
	}

	std::string value()
	{
		return pick<std::string>({ "\"" + text() + "\"", "\"" + text() + "\"", "\"" + text() + "\"", "5", "0", "-3", "900.7", "1e30", "99999999999", "null", "true", "[]", "{}", "[\"a.read\",\"b\"]", "[\"a\",1,\"\",\"b\\u0000c\",null]",
		    "[{\"msg\":\"" + text() + "\"}]", "[{\"msg\":4}]", "[\"no\",{\"msg\":\"b\"}]", "{\"VERSION\":\"" + pick<std::string>({ "5.0.0", "v5.1", "V4.9", "", "10", "0", "vv5", "beta", "4", "5-rc1" }) + "\"}", "{\"VERSION\":5}" });
	}

	std::string answerWith(const std::vector<std::string>& names)
	{
		if (below(12) == 0)
			return pick<std::string>({ "", "<html>no</html>", "[]", "\"text\"", "{", "null", std::string(300, 'x'), "{\"detail\":" });

		std::string json = "{";
		for (const auto& name : names)
			if (below(5) != 0)
				json += (json.size() > 1 ? ",\"" : "\"") + name + "\":" + value();
		return json + "}";
	}

	void start(const std::vector<Answer>& list)
	{
		std::unique_lock<std::mutex> lock(mutex);
		answers = list;
		sent = 0;
		told.clear();
	}

	std::vector<Answer> randomAnswers(const std::vector<std::string>& names)
	{
		std::vector<Answer> list;
		for (int i = 0; i < 3; ++i)
			list.push_back({ pick<int>({ 200, 200, 200, 200, 201, 299, 300, 400, 401, 403, 404, 429, 500 }), answerWith(names) });
		return list;
	}

	Romm::RommConfig randomConfig()
	{
		Romm::RommConfig config;
		const std::string http = "http://" + site;
		config.url = pick<std::string>({ http, http, http + "/", http + "/sub//", "HTTP://" + site, " " + http + " ", "http://" + closed, "" });
		config.allowSelfSigned = below(2) == 0;
		config.clientDeviceId = pick<std::string>({ "", "device \"1\"" });
		config.token = pick<std::string>({ "", "old token" });
		config.username = "someone";
		return config;
	}

	std::string shown(const Romm::RommConfig& config)
	{
		return config.token + "|" + config.tokenExpiresAt + "|" + config.deviceId + "|" + config.pairedUrl + "|" + config.scopes + "|" + config.username + "|" + config.clientDeviceId + "\n";
	}

	// The requests, the files and the configuration at the end
	template <typename Code>
	std::string run(const Code& code, Romm::RommConfig config, const std::atomic<bool>* cancel)
	{
		const bool isNew = config.clientDeviceId.empty();
		const std::string result = code(config, cancel);
		// A request that is cancelled can reach the server or not
		std::string text = (cancel->load() ? "" : told) + files() + shown(config) + result;
		if (isNew && !config.clientDeviceId.empty())
			text = Utils::String::replace(text, config.clientDeviceId, "a-new-device");
		return text;
	}

	template <typename Result>
	std::string shownResult(const Result& result)
	{
		return std::to_string(result.status) + " " + yes(result.cancelled) + result.body + "\n";
	}

	// The same steps for both codes: Call is given the configuration and tells what it got
	template <typename Mine, typename Old>
	void compare(const std::string& what, const std::vector<std::string>& names, const Mine& mine, const Old& old)
	{
		const auto list = randomAnswers(names);
		const Romm::RommConfig config = randomConfig();
		const std::atomic<bool> cancel(below(20) == 0);

		start(list);
		const std::string text = run(mine, config, &cancel);
		start(list);
		check(text, run(old, config, &cancel), what + " with " + list.front().text);
	}

	template <typename Info>
	std::string shownInfo(const Info& info)
	{
		return yes(info.reachable) + yes(info.supportsDevicePairing) + info.version + "|" + info.error;
	}

	template <typename Request>
	std::string shownRequest(const Request& request)
	{
		if (!request.ok)
			return "no: " + request.error;
		return request.deviceCode + "|" + request.userCode + "|" + request.verificationUrl + "|" + request.pairingPageUrl + "|" + std::to_string(request.interval) + "|" + std::to_string(request.expiresIn);
	}

	using Config = Romm::RommConfig;
	using Cancel = const std::atomic<bool>*;

	void comparePairing()
	{
		compare("server", { "SYSTEM", "detail" }, [](Config& config, Cancel cancel)
		    { return shownInfo(Romm::probeServer(config.url, config.allowSelfSigned, cancel)); }, [](Config& config, Cancel cancel)
		    { return shownInfo(OldRomm::probeServer(config.url, config.allowSelfSigned, cancel)); });

		compare("start", { "device_code", "user_code", "verification_path", "verification_path_complete", "interval", "expires_in", "detail" }, [](Config& config, Cancel cancel)
		    { return shownRequest(Romm::startDevicePairing(config, cancel)); }, [](Config& config, Cancel cancel)
		    { return shownRequest(OldRomm::startDevicePairing(config, cancel)); });

		const std::string code = pick<std::string>({ "", " ", " AB\"C ", "123" });
		compare("poll", { "access_token", "expires_at", "device_id", "scopes", "username", "detail" }, [code](Config& config, Cancel cancel)
		    {
			std::string error;
			const auto state = static_cast<int>(Romm::pollDevicePairing(config, code, error, cancel));
			return std::to_string(state) + error; }, [code](Config& config, Cancel cancel)
		    {
			std::string error;
			const auto state = static_cast<int>(OldRomm::pollDevicePairing(config, code, error, cancel));
			return std::to_string(state) + error; });

		compare("exchange", { "raw_token", "expires_at", "device_id", "scopes", "username", "detail" }, [code](Config& config, Cancel cancel)
		    {
			std::string error;
			return yes(Romm::exchangePairingCode(config, code, error, cancel)) + error; }, [code](Config& config, Cancel cancel)
		    {
			std::string error;
			return yes(OldRomm::exchangePairingCode(config, code, error, cancel)) + error; });
	}

	template <typename Client>
	std::string use(Client client, Cancel cancel, int kind, const std::string& path, const std::string& body)
	{
		// How it moves depends on the time: romm_client_tests.cpp looks at it
		auto progress = [](int, long long) {};
		switch (kind)
		{
		case 0:
			return shownResult(client.get(path, cancel, 20, false));
		case 1:
			return shownResult(client.postJson(path, body, cancel, true));
		case 2:
			return shownResult(client.postMultipart(path, body, "limit", cancel));
		default:
			return shownResult(client.download(path, (home / "a file").string(), progress, cancel));
		}
	}

	template <typename Body>
	std::string form(const std::string& name, const std::string& value)
	{
		Body body;
		body.addField(name, value);
		body.addField(value, name, "text/plain");
		body.addFile(name, value, std::string("\0\r\n", 3) + name);
		return Utils::String::replace(body.finish(), body.boundary(), "limit");
	}

	void compareRequests()
	{
		const int kind = below(4);
		const std::string path = pick<std::string>({ "", "/api/roms/1/content/a b.zip?file_ids=3", "api/x", " ", "//a" });
		const std::string body = pick<std::string>({ "", "{\"a\":1}", std::string("a\0b", 3) });
		compare("request", { "detail" }, [&](Config& config, Cancel cancel)
		    { return use(Romm::RommClient(config), cancel, kind, path, body); }, [&](Config& config, Cancel cancel)
		    { return use(OldRomm::RommClient(config), cancel, kind, path, body); });

		const std::string name = pick<std::string>({ "", "saveFile", "a\"b" });
		const std::string value = pick<std::string>({ "", "Game (France).srm", "a\"\r\nb", "\xC3\xA9" });
		check(form<Romm::MultipartBody>(name, value), form<OldRomm::MultipartBody>(name, value), "form");

		const Romm::HttpResult result{ pick<int>({ 200, 404, -1 }), answerWith({ "detail" }), below(10) == 0 };
		check(Romm::errorDetail(result), OldRomm::errorDetail({ result.status, result.body, result.cancelled }), "error " + result.body);
	}
}   // namespace

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-romm-XXXXXX").string();
	home = mkdtemp(pattern.data());

	httplib::Server server;
	server.set_keep_alive_max_count(1);   // no thread waits for a client that left
	server.Get(".*", answer);
	server.Post(".*", answer);
	site = "127.0.0.1:" + std::to_string(server.bind_to_any_port("127.0.0.1"));
	std::thread thread([&server]
	    { server.listen_after_bind(); });
	while (!server.is_running())
		std::this_thread::sleep_for(std::chrono::milliseconds(5));

	for (int i = 0; i < 300; ++i)
	{
		comparePairing();
		compareRequests();
	}

	server.stop();
	thread.join();
	fs::remove_all(home);

	if (failures > 0)
		std::fprintf(stderr, "%d differences\n", failures);
	else
		std::puts("All the tests passed");
	return failures == 0 ? 0 : 1;
}
