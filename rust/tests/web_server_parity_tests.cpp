// Compares the web server with the C++ code that it replaced (reference/): the same requests, sent to both, on two
// folders with the same files. Built with -DES_TESTS=ON, run with ctest.

#include "Log.h"
#include "Settings.h"
#include "es_rust_web.h"
#include "reference/OldWebServer.h"
#include "services/httplib.h"
#include "utils/RustText.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <regex>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using Utils::RustText::text;
using Utils::RustText::view;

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

Settings::Settings() = default;
Settings* Settings::getInstance()
{
	static Settings settings;
	return &settings;
}
bool Settings::getBool(const std::string&) { return false; }
std::string Settings::getString(const std::string&) { return "pw"; }

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced
	std::string newRoot;

	bool chance(unsigned int of) { return generator() % of == 0; }

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	// The files of the resources, with their content
	bool findResource(const std::string& path, std::string& content)
	{
		if (path != ":/window_icon_256.png" && path != ":/help/a.svg" && path != ":/services/a b.js" && path != ":/services/x/y.JPG" && path != ":/services/z")
			return false;
		content = "content of " + path;
		return true;
	}

	bool isPublic(void*) { return false; }
	void password(void*, void* out, EsAppend append) { append(out, reinterpret_cast<const uint8_t*>("pw"), 2); }
	void folders(void*, EsWebFolders* folders) { es_web_add_folder(folders, view("bios"), view("BIOS"), view(newRoot)); }
	void answer(void*, EsWebPage, const EsWebAsked*, EsWebAnswer*) {}
	void log(void*, bool, EsText) {}

	bool resource(void*, EsText path, void* out, EsAppend append)
	{
		std::string content;
		const bool found = findResource(text(path), content);
		append(out, reinterpret_cast<const uint8_t*>(content.data()), content.size());
		return found;
	}

	void write(const fs::path& file, const std::string& content)
	{
		fs::create_directories(file.parent_path());
		std::ofstream(file, std::ios::binary) << content;
		// The same time for the files of both, that are not written in the same second
		static const auto start = fs::file_time_type::clock::now();
		fs::last_write_time(file, start - std::chrono::hours(48) * content.size());
	}

	void makeFiles(const fs::path& root)
	{
		write(root / "a", "a file");
		write(root / "sub/b c.bin", std::string("\0\r\n\xFF", 4));
		write(root / "sub/deep/\xC3\xA9\"\n.txt", std::string(100000, 'x'));
		write(root.parent_path() / "secret", "a secret");
		fs::create_directory(root / "empty");
		fs::create_directory_symlink(root.parent_path(), root / "out");
		fs::create_directory_symlink(root / "sub", root / "in");
		fs::create_symlink(root / "nowhere", root / "lost");
	}

	// All the files with what they have. The dates are not compared: they change with the content.
	std::string tree(const fs::path& root)
	{
		std::vector<std::string> lines;
		for (const auto& entry : fs::recursive_directory_iterator(root))
		{
			std::string line = entry.path().lexically_relative(root).string();
			if (entry.is_symlink())
				line += " -> ";
			else if (entry.is_regular_file())
			{
				std::ifstream stream(entry.path(), std::ios::binary);
				line += " : " + std::string(std::istreambuf_iterator<char>(stream), {});
			}
			lines.push_back(line);
		}
		std::sort(lines.begin(), lines.end());
		std::string all;
		for (const auto& line : lines)
			all += line + "\n";
		return all;
	}

	struct Request
	{
		std::string method;
		std::string address;
		httplib::Headers headers;
		std::string body;
	};

	std::string path()
	{
		std::string path;
		for (unsigned int count = generator() % 4; count > 0; --count)
			path += pick({ "a", "sub", "sub/", "b%20c.bin", "/", "deep", "empty", "new", "new/", "out", "in", "in/", "lost", "..", "/../", "%2E%2E/", "secret", "%00", "\\", "sub/deep/%C3%A9%22%0A.txt", "+" });
		return path;
	}

	Request randomRequest()
	{
		Request request;
		request.headers.emplace("Host", chance(20) ? "evil.example" : "localhost:1234");
		const std::string root = chance(30) ? "?root=saves" : "?root=bios";
		const std::string place = root + "&path=" + path();
		switch (generator() % 9)
		{
		case 0:
			request = { "GET", pick({ "/files/roots", "/", "/index.html", "/favicon.png", "/files", "/files/other", "/files/list" }), request.headers, "" };
			break;
		case 1:
			request = { "GET", "/files/list" + place, request.headers, "" };
			break;
		case 2:
			request = { "GET", "/files/download" + place + pick({ "", "&inline=1", "&inline=0" }), request.headers, "" };
			break;
		case 3:
			request = { "GET", pick({ "/resources/", "/", "/x/" }) + pick({ "help/a.svg", "a%20b.js", "y.JPG", "z", "", "missing", "services/z", "x/y.JPG", "window_icon_256.png" }), request.headers, "" };
			break;
		case 4:
		case 5:
			request = { "PUT", "/files/upload" + place + pick({ "", "&overwrite=1" }), request.headers, chance(4) ? "" : std::string(generator() % 70000, 'n') };
			break;
		case 6:
			request = { "PUT", "/files/mkdir" + place, request.headers, "" };
			break;
		case 7:
			request = { "PUT", "/files/rename" + place + "&to=" + path(), request.headers, "" };
			break;
		default:
			request = { chance(20) ? "POST" : "DELETE", "/files" + place + pick({ "", "&recursive=1" }), request.headers, "" };
			break;
		}
		return request;
	}

	// The files of a folder, in an order that does not depend on the disk. The date of what was just written is left
	// out: a second can start between the two servers.
	std::string sorted(const std::string& list)
	{
		static const std::regex entry("\\{\"name\":(\\\\.|[^{}\\\\])*\\}");
		static const std::regex date("\"mtime\":(\\d+)");
		const auto start = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()) - 3600;
		std::vector<std::string> entries;
		for (std::sregex_iterator it(list.begin(), list.end(), entry), end; it != end; ++it)
		{
			std::string found = it->str();
			std::smatch when;
			if (std::regex_search(found, when, date) && std::stoll(when[1].str()) > start)
				found = when.prefix().str() + "now" + when.suffix().str();
			entries.push_back(found);
		}
		std::sort(entries.begin(), entries.end());
		std::string all = std::regex_replace(list, entry, "");
		for (const auto& found : entries)
			all += "\n" + found;
		return all;
	}

	// What the server answers. The folder is replaced, as the two servers have their own.
	std::string ask(int port, const Request& request, const std::string& folder)
	{
		httplib::Client client("127.0.0.1", port);
		httplib::Request asked;
		asked.method = request.method;
		asked.path = request.address;
		asked.headers = request.headers;
		asked.body = request.body;
		httplib::Response answer;
		if (!client.send(asked, answer))
			return "no answer";

		std::string text = std::to_string(answer.status);
		for (const char* name : { "Content-Type", "Content-Disposition", "Content-Range", "Location", "WWW-Authenticate", "X-Content-Type-Options" })
			text += std::string("\n") + name + ": " + answer.get_header_value(name);
		text += "\n" + (request.address.starts_with("/files/list") && answer.status == 200 ? sorted(answer.body) : answer.body);
		for (size_t place = text.find(folder); place != std::string::npos; place = text.find(folder))
			text.replace(place, folder.size(), "FOLDER");
		return text;
	}

	void compare(const Request& request, int newPort, int oldPort)
	{
		std::string mine = ask(newPort, request, newRoot);
		std::erase(mine, '\r');
		std::string old = ask(oldPort, request, OldWebServer::rootFolder);
		std::erase(old, '\r');   // the ends of the lines of the home page changed
		if (mine != old && ++failures <= 10)
			std::fprintf(stderr, "FAILED %s %s\n--- Rust\n%.700s\n--- C++\n%.700s\n", request.method.c_str(), request.address.c_str(), mine.c_str(), old.c_str());

		// A part of a file that is not empty. The old code also cut its errors.
		if (request.method == "GET" && !request.headers.contains("Range") && mine.starts_with("200") && !mine.ends_with(": nosniff\n") && request.address != "/index.html" && !request.address.starts_with("/files/list") && chance(2))
		{
			Request part = request;
			part.headers.emplace("Range", pick({ "bytes=0-3", "bytes=2-", "bytes=-2", "bytes=1-1" }));
			compare(part, newPort, oldPort);
		}
	}
}   // namespace

ResourceData OldWebServer::resourceFile(const std::string& path)
{
	std::string content;
	if (!findResource(path, content))
		return { nullptr, 0 };
	const std::shared_ptr<unsigned char> data(new unsigned char[content.size()], std::default_delete<unsigned char[]>());
	std::memcpy(data.get(), content.data(), content.size());
	return { data, content.size() };
}

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-web-server-XXXXXX").string();
	const fs::path home = mkdtemp(pattern.data());
	newRoot = (home / "new/bios").string();
	OldWebServer::rootFolder = (home / "old/bios").string();

	httplib::Server old;
	old.set_keep_alive_max_count(1);
	OldWebServer::registerRoutes(old);
	const int oldPort = old.bind_to_any_port("127.0.0.1");
	std::thread thread([&old]
	    { old.listen_after_bind(); });
	while (!old.is_running())
		std::this_thread::sleep_for(std::chrono::milliseconds(5));

	const EsWebHost host = { nullptr, isPublic, password, folders, resource, answer, log };
	EsWebServer* server = es_web_start(false, 0, &host);

	for (int round = 0; round < 60; ++round)
	{
		fs::remove_all(home / "new");
		fs::remove_all(home / "old");
		makeFiles(newRoot);
		makeFiles(OldWebServer::rootFolder);
		for (int i = 0; i < 40; ++i)
			compare(randomRequest(), es_web_port(server), oldPort);
		if (tree(home / "new") != tree(home / "old") && ++failures <= 10)
			std::fprintf(stderr, "FAILED: the files are not the same\n");
	}

	es_web_stop(server);
	old.stop();
	thread.join();
	fs::remove_all(home);

	if (failures > 0)
		std::fprintf(stderr, "%d differences\n", failures);
	else
		std::puts("All the tests passed");
	return failures == 0 ? 0 : 1;
}
