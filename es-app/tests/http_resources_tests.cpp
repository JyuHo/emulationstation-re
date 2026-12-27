// The files that the web server gives: the ones of the resources, and nothing else. Built with -DES_TESTS=ON, run with
// ctest.

#include "resources/ResourceManager.h"
#include "services/HttpServerThreadInternal.h"
#include "services/httplib.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

namespace fs = std::filesystem;

namespace
{
	int failures = 0;
	fs::path resources;

	void check(int line, bool result, const std::string& text)
	{
		if (!result)
		{
			++failures;
			std::fprintf(stderr, "%s:%d: %s failed\n", __FILE__, line, text.c_str());
		}
	}

#define CHECK(x) check(__LINE__, (x), #x)

	void write(const fs::path& file, const std::string& text)
	{
		fs::create_directories(file.parent_path());
		std::ofstream(file, std::ios::binary) << text;
	}
}   // namespace

// What the tested code needs from the rest of ES. The resources are in one folder.
std::shared_ptr<ResourceManager> ResourceManager::sInstance;

ResourceManager::ResourceManager() = default;

std::shared_ptr<ResourceManager>& ResourceManager::getInstance()
{
	if (!sInstance)
		sInstance = std::shared_ptr<ResourceManager>(new ResourceManager());
	return sInstance;
}

const ResourceData ResourceManager::getFileData(const std::string& path) const
{
	std::ifstream stream(resources.string() + "/" + path.substr(2), std::ios::binary);
	if (!stream.is_open())
		return { nullptr, 0 };

	const std::string text{ std::istreambuf_iterator<char>(stream), {} };
	const std::shared_ptr<unsigned char> data(new unsigned char[text.size() + 1], std::default_delete<unsigned char[]>());
	std::memcpy(data.get(), text.c_str(), text.size() + 1);
	return { data, text.size() };
}

std::string HttpServerThread::getMimeType(const std::string&)
{
	return "text/plain";
}
bool isAllowed(const httplib::Request&, httplib::Response&)
{
	return true;
}

int main()
{
	std::string pattern = (fs::temp_directory_path() / "es-resources-XXXXXX").string();
	const fs::path home = mkdtemp(pattern.data());
	resources = home / "resources";
	write(resources / "help" / "a..b.svg", "a picture");
	write(resources / "services" / "page.html", "a page");
	write(home / "password.txt", "a secret");

	httplib::Server server;
	server.set_keep_alive_max_count(1);   // stops at once
	registerResourceRoutes(&server);
	const int port = server.bind_to_any_port("127.0.0.1");
	std::thread thread([&server]
	    { server.listen_after_bind(); });
	while (!server.is_running())
		std::this_thread::sleep_for(std::chrono::milliseconds(5));

	auto get = [port](const std::string& page)
	{
		httplib::Client client("127.0.0.1", port);
		const auto answer = client.Get(page.c_str());
		return answer ? std::to_string(answer->status) + " " + answer->body : "no answer";
	};

	CHECK(get("/resources/help/a..b.svg") == "200 a picture");
	CHECK(get("/page.html") == "200 a page");
	CHECK(get("/resources/missing") == "404 404 not found");
	for (const std::string page : { "/resources/../password.txt", "/resources/help/../../password.txt", "/resources/%2e%2e/password.txt", "/resources/..%2fpassword.txt",
	         "/../../password.txt", "/%2E%2E/..//password.txt" })
		check(__LINE__, get(page) == "404 404 not found", page + " gave " + get(page));

	server.stop();
	thread.join();
	fs::remove_all(home);

	if (failures == 0)
		std::puts("All the tests passed");
	return failures == 0 ? 0 : 1;
}
