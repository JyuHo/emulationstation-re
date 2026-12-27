#include "OldWebServer.h"

#include "Log.h"
#include "Settings.h"
#include "services/HttpFileAccess.h"
#include "services/httplib.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace OldWebServer
{
namespace HttpFileApi
{
	struct Root
	{
		std::string id;    // "bios", "saves", "config", "roms/snes"...
		std::string name;  // label for the UI
		std::string path;  // absolute path on disk
	};

	std::vector<Root> getRoots();

	void registerRoutes(httplib::Server* server, const std::function<bool(const httplib::Request&, httplib::Response&)>& isAllowed);
}

namespace HttpFileApi
{
	// JSON error body and status, used by every route.
	void sendError(httplib::Response& res, int status, const std::string& message);

	// Password and loopback check; fills the response and logs when it refuses.
	bool checkAccess(const httplib::Request& req, httplib::Response& res);

	// Root and resolved path named by the query; sends the error itself when it refuses.
	bool getTarget(const httplib::Request& req, httplib::Response& res, Root& root, std::string& path, const char* pathParam = "path");

	// Whether `path` is the root folder itself, which must not be renamed, overwritten or deleted.
	bool isRootPath(const Root& root, const std::string& path);

	// JSON string escaping and RFC 5987 file name encoding for the responses.
	std::string jsonEscape(const std::string& text);
	std::string percentEncode(const std::string& text);

	// File timestamp as seconds since the epoch, for the list response.
	long long toUnixTime(const std::filesystem::file_time_type& time);

	void registerReadRoutes(httplib::Server* server, const std::function<bool(const httplib::Request&, httplib::Response&)>& isAllowed);
	void registerWriteRoutes(httplib::Server* server, const std::function<bool(const httplib::Request&, httplib::Response&)>& isAllowed);
}   // namespace HttpFileApi


namespace HttpFileApi
{

// ---------------------------------------------------------------------------------------------
// Roots and paths
// ---------------------------------------------------------------------------------------------

static bool isDirectory(const std::string& path)
{
	std::error_code ec;
	return !path.empty() && fs::is_directory(path, ec);
}

// ---------------------------------------------------------------------------------------------
// Access control
// ---------------------------------------------------------------------------------------------

void sendError(httplib::Response& res, int status, const std::string& message)
{
	res.status = status;
	res.set_content("{\"error\":\"" + message + "\"}", "application/json");
}

bool checkAccess(const httplib::Request& req, httplib::Response& res)
{
	auto access = HttpFileAccess::check(req.remote_addr, req.get_header_value("Host"), req.get_header_value("Authorization"), Settings::getInstance()->getString("WebAccessPassword"));
	if (access == HttpFileAccess::Access::Granted)
		return true;

	if (access == HttpFileAccess::Access::NoPassword)
	{
		LOG(LogWarning) << "HttpFileApi : file access refused for " << req.remote_addr << ", no web access password is set";
		sendError(res, 403, "Set a web access password in the EmulationStation menu to manage files from the network");
		return false;
	}

	if (access == HttpFileAccess::Access::WrongPassword)
	{
		LOG(LogWarning) << "HttpFileApi : wrong password from " << req.remote_addr;
		std::this_thread::sleep_for(std::chrono::seconds(1)); // slows down password guessing
	}

	res.set_header("WWW-Authenticate", "Basic realm=\"EmulationStation\", charset=\"UTF-8\"");
	sendError(res, 401, "Password required");
	return false;
}

// ---------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------

std::string jsonEscape(const std::string& s)
{
	std::string out;
	out.reserve(s.size() + 2);

	for (unsigned char c : s)
	{
		switch (c)
		{
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if (c < 0x20)
			{
				char buf[8];
				snprintf(buf, sizeof(buf), "\\u%04x", c);
				out += buf;
			}
			else
				out += (char)c;
		}
	}

	return out;
}

// RFC 5987 value for Content-Disposition: everything but unreserved characters is encoded
std::string percentEncode(const std::string& s)
{
	std::string out;
	for (unsigned char c : s)
	{
		if (isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~')
			out += (char)c;
		else
		{
			char buf[4];
			snprintf(buf, sizeof(buf), "%%%02X", c);
			out += buf;
		}
	}

	return out;
}

long long toUnixTime(const fs::file_time_type& time)
{
	auto sys = std::chrono::clock_cast<std::chrono::system_clock>(time);
	return std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
}

// Finds the root and the path named by ?root= and ?path=, after the access check. Sends the error itself.
bool getTarget(const httplib::Request& req, httplib::Response& res, Root& root, std::string& path, const char* pathParam)
{
	if (!checkAccess(req, res))
		return false;

	std::string rootId = req.get_param_value("root");
	bool found = false;

	for (auto& r : getRoots())
	{
		if (r.id == rootId)
		{
			root = r;
			found = true;
			break;
		}
	}

	if (!found)
	{
		sendError(res, 404, "Unknown root");
		return false;
	}

	if (!HttpFileAccess::resolvePath(root.path, req.get_param_value(pathParam), path, false))
	{
		LOG(LogWarning) << "HttpFileApi : path outside of " << root.id << " refused : " << req.get_param_value(pathParam);
		sendError(res, 403, "Path outside of the root");
		return false;
	}

	return true;
}

bool isRootPath(const Root& root, const std::string& path)
{
	std::error_code ec;
	return fs::equivalent(root.path, path, ec);
}

// ---------------------------------------------------------------------------------------------
// Routes
// ---------------------------------------------------------------------------------------------

void registerRoutes(httplib::Server* server, const std::function<bool(const httplib::Request&, httplib::Response&)>& isAllowed)
{
	registerReadRoutes(server, isAllowed);
	registerWriteRoutes(server, isAllowed);
}

}   // namespace HttpFileApi

namespace HttpFileApi
{
	void registerReadRoutes(httplib::Server* server, const std::function<bool(const httplib::Request&, httplib::Response&)>& isAllowed)
	{
		server->Get("/files/roots", [isAllowed](const httplib::Request& req, httplib::Response& res)
		    {
		if (!isAllowed(req, res) || !checkAccess(req, res))
			return;

		std::string json = "[";
		bool first = true;

		for (auto& root : getRoots())
		{
			if (!first)
				json += ',';

			json += "{\"id\":\"" + jsonEscape(root.id) + "\",\"name\":\"" + jsonEscape(root.name) + "\",\"path\":\"" + jsonEscape(root.path) + "\"}";
			first = false;
		}

		json += ']';
		res.set_content(json, "application/json"); });

		server->Get("/files/list", [isAllowed](const httplib::Request& req, httplib::Response& res)
		    {
		Root root;
		std::string path;
		if (!isAllowed(req, res) || !getTarget(req, res, root, path))
			return;

		std::error_code ec;
		if (!fs::is_directory(path, ec))
		{
			sendError(res, 404, "Folder not found");
			return;
		}

		std::vector<std::string> entries;

		for (auto it = fs::directory_iterator(path, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
		{
			std::error_code fileEc;
			bool dir = it->is_directory(fileEc);
			unsigned long long size = dir ? 0 : it->file_size(fileEc);
			if (fileEc)
				size = 0;

			long long mtime = 0;
			auto time = it->last_write_time(fileEc);
			if (!fileEc)
				mtime = toUnixTime(time);

			entries.push_back("{\"name\":\"" + jsonEscape(it->path().filename().string()) + "\",\"dir\":" + (dir ? "true" : "false") +
				",\"size\":" + std::to_string(size) + ",\"mtime\":" + std::to_string(mtime) + "}");
		}

		if (ec)
		{
			sendError(res, 500, "Cannot read the folder");
			return;
		}

		std::string relative = fs::path(path).lexically_relative(fs::canonical(root.path, ec)).generic_string();
		if (relative == ".")
			relative = "";

		std::string json = "{\"root\":\"" + jsonEscape(root.id) + "\",\"path\":\"" + jsonEscape(relative) + "\",\"entries\":[";
		for (size_t i = 0; i < entries.size(); i++)
			json += (i ? "," : "") + entries[i];

		json += "]}";
		res.set_content(json, "application/json"); });

		server->Get("/files/download", [isAllowed](const httplib::Request& req, httplib::Response& res)
		    {
		Root root;
		std::string path;
		if (!isAllowed(req, res) || !getTarget(req, res, root, path))
			return;

		std::error_code ec;
		if (!fs::is_regular_file(path, ec))
		{
			sendError(res, 404, "File not found");
			return;
		}

		auto size = fs::file_size(path, ec);
		auto file = std::make_shared<std::ifstream>(path, std::ios::binary);
		if (ec || !file->is_open())
		{
			sendError(res, 500, "Cannot read the file");
			return;
		}

		std::string name = fs::path(path).filename().string();

		if (req.get_param_value("inline") == "1")
			res.set_header("Content-Type", "text/plain; charset=utf-8"); // shown as text, never run as a page
		else
		{
			res.set_header("Content-Type", "application/octet-stream");
			res.set_header("Content-Disposition", "attachment; filename*=UTF-8''" + percentEncode(name));
		}

		res.set_header("X-Content-Type-Options", "nosniff");

		// As in master: a provider without anything to give would cut the connection
		if (size == 0)
			return;

		res.set_content_provider((size_t)size, [file](size_t offset, size_t length, httplib::DataSink& sink)
		{
			char buffer[64 * 1024];

			file->seekg((std::streamoff)offset);
			size_t toRead = std::min(length, sizeof(buffer));
			file->read(buffer, (std::streamsize)toRead);

			auto read = file->gcount();
			if (read <= 0)
				return false;

			sink.write(buffer, (size_t)read);
			return true;
		}); });
	}
}   // namespace HttpFileApi

namespace HttpFileApi
{
	void registerWriteRoutes(httplib::Server* server, const std::function<bool(const httplib::Request&, httplib::Response&)>& isAllowed)
	{
		server->Put("/files/upload", [isAllowed](const httplib::Request& req, httplib::Response& res, const httplib::ContentReader& reader)
		    {
		// A refused upload must still read its body: left in the connection, it would be parsed as the next request
		bool bodyRead = false;
		std::shared_ptr<void> drainOnExit(nullptr, [&](void*)
		{
			if (!bodyRead)
				reader([](const char*, size_t) { return true; });
		});

		Root root;
		std::string path;
		if (!isAllowed(req, res) || !getTarget(req, res, root, path))
			return;

		std::error_code ec;
		if (isRootPath(root, path) || fs::is_directory(path, ec))
		{
			sendError(res, 400, "The path must name a file");
			return;
		}

		if (fs::exists(path, ec) && req.get_param_value("overwrite") != "1")
		{
			sendError(res, 409, "The file already exists");
			return;
		}

		fs::path target(path);
		std::string partial = (target.parent_path() / ("." + target.filename().string() + ".part")).string();

		bool ok;
		{
			std::ofstream out(partial, std::ios::binary | std::ios::trunc);
			if (!out.is_open())
			{
				sendError(res, 500, "Cannot write the file");
				return;
			}

			bodyRead = true;
			ok = reader([&out](const char* data, size_t length)
			{
				out.write(data, (std::streamsize)length);
				return out.good();
			});

			out.close();
			ok = ok && !out.fail();
		}

		if (!ok)
		{
			fs::remove(partial, ec);
			sendError(res, 500, "Upload interrupted");
			return;
		}

		fs::rename(partial, path, ec);
		if (ec)
		{
			fs::remove(partial, ec);
			sendError(res, 500, "Cannot write the file");
			return;
		}

		LOG(LogInfo) << "HttpFileApi : uploaded " << path;

		res.status = 201;
		res.set_content("{\"ok\":true}", "application/json"); });

		server->Put("/files/mkdir", [isAllowed](const httplib::Request& req, httplib::Response& res)
		    {
		Root root;
		std::string path;
		if (!isAllowed(req, res) || !getTarget(req, res, root, path))
			return;

		std::error_code ec;
		if (fs::exists(path, ec))
		{
			sendError(res, 409, "Already exists");
			return;
		}

		if (!fs::create_directory(path, ec))
		{
			sendError(res, 500, "Cannot create the folder");
			return;
		}

		res.status = 201;
		res.set_content("{\"ok\":true}", "application/json"); });

		server->Put("/files/rename", [isAllowed](const httplib::Request& req, httplib::Response& res)
		    {
		Root root;
		std::string path;
		if (!isAllowed(req, res) || !getTarget(req, res, root, path))
			return;

		std::string destination;
		if (!HttpFileAccess::resolvePath(root.path, req.get_param_value("to"), destination, false))
		{
			sendError(res, 403, "Path outside of the root");
			return;
		}

		std::error_code ec;
		if (isRootPath(root, path) || isRootPath(root, destination) || !fs::exists(fs::symlink_status(path, ec)))
		{
			sendError(res, 400, "Nothing to rename");
			return;
		}

		if (fs::exists(fs::symlink_status(destination, ec)))
		{
			sendError(res, 409, "The destination already exists");
			return;
		}

		fs::rename(path, destination, ec);
		if (ec)
		{
			sendError(res, 500, "Cannot rename");
			return;
		}

		res.set_content("{\"ok\":true}", "application/json"); });

		server->Delete("/files", [isAllowed](const httplib::Request& req, httplib::Response& res)
		    {
		Root root;
		std::string path;
		if (!isAllowed(req, res) || !getTarget(req, res, root, path))
			return;

		std::error_code ec;
		if (isRootPath(root, path))
		{
			sendError(res, 400, "A root cannot be deleted");
			return;
		}

		auto status = fs::symlink_status(path, ec);
		if (!fs::exists(status))
		{
			sendError(res, 404, "Not found");
			return;
		}

		if (fs::is_directory(status))
		{
			if (req.get_param_value("recursive") == "1")
				fs::remove_all(path, ec); // does not follow the links it finds inside
			else if (!fs::is_empty(path, ec))
			{
				sendError(res, 409, "The folder is not empty");
				return;
			}
			else
				fs::remove(path, ec);
		}
		else
			fs::remove(path, ec);

		if (ec)
		{
			sendError(res, 500, "Cannot delete");
			return;
		}

		LOG(LogInfo) << "HttpFileApi : deleted " << path;

		res.set_content("{\"ok\":true}", "application/json"); });
	}
}   // namespace HttpFileApi

static std::map<std::string, std::string> mimeTypes = 
{
	{ "txt", "text/plain" },
	{ "html", "text/html" },
	{ "htm", "text/html" },
	{ "css", "text/css" },
	{ "jpeg", "image/jpg" },
	{ "jpg", "image/jpg" },
	{ "png", "image/png" },
	{ "gif", "image/gif" },
	{ "webp", "image/webp" },
	{ "svg", "image/svg+xml" },
	{ "ico", "image/x-icon" },
	{ "json", "application/json" },
	{ "pdf", "application/pdf" },
	{ "js", "application/javascript" },
	{ "wasm", "application/wasm" },
	{ "xml", "application/xml" },
	{ "xhtml", "application/xhtml+xml" }
};

std::string getMimeType(const std::string &path)
{
	auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(path));
	if (ext[0] == '.')
		ext = ext.substr(1);

	auto it = mimeTypes.find(ext);
	if (it != mimeTypes.cend())
		return it->second;
	
	return "text/plain";
}

bool isAllowed(const httplib::Request& req, httplib::Response& res)
{
	if (req.remote_addr != "127.0.0.1" && !Settings::getInstance()->getBool("PublicWebAccess"))
	{
		LOG(LogWarning) << "HttpServerThread : Access disabled for " + req.remote_addr;

		res.set_content("403 - Forbidden", "text/html");
		res.status = 403;
		return false;
	}

	return true;
}


void registerHomeRoutes(httplib::Server* server)
{
	server->Get("/", [=](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		res.set_redirect("/index.html"); });

	server->Get("/favicon.png", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		auto data = resourceFile(":/window_icon_256.png");
		if (data.ptr)
			res.set_content((char*)data.ptr.get(), data.length, "image/png"); });

	server->Get("/index.html", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		auto data = resourceFile(":/services/index.html");
		if (data.ptr)
		{
			res.set_content((char*)data.ptr.get(), data.length, "text/html");
			return;
		}

		res.set_content(
			"<!DOCTYPE html>\r\n"
		    "<html lang='fr'>\r\n"
			"<head>\r\n"			
			"<title>EmulationStation services</title>\r\n"
			"<link rel=\"shortcut icon\" href=\"favicon.png\">\r\n"
			"</head>\r\n"
			"<body style='font-family: Open Sans, sans-serif;'>\r\n"
			"<p>EmulationStation services</p>\r\n"

			"<script type='text/javascript'>\r\n"

			"function quitES() {\r\n"
			"var xhr = new XMLHttpRequest();\r\n"			
			"xhr.open('GET', '/quit');\r\n"
			"xhr.send(); }\r\n"

			"function reloadGamelists() {\r\n"
			"var xhr = new XMLHttpRequest();\r\n"
			"xhr.open('GET', '/reloadgames');\r\n"
			"xhr.send(); }\r\n"

			"function emuKill() {\r\n"
			"var xhr = new XMLHttpRequest();\r\n"
			"xhr.open('GET', '/emukill');\r\n"
			"xhr.send(); }\r\n"

			"</script>\r\n"

			"<img src='vid.jpg'/>\r\n"

			"<input type='button' value='Reload games' onClick='reloadGamelists()'/>\r\n"
			"<br/>"
			"<input type='button' value='Quit' onClick='quitES()'/>\r\n"
			"<br/>"
			"<input type='button' value='Kill emulator' onClick='emuKill()'/>\r\n"

			"</body>\r\n</html>", "text/html"); });
}

void registerResourceRoutes(httplib::Server* server)
{
	server->Get(R"(/resources/(/?.*))", [](const httplib::Request& req, httplib::Response& res)   // (.*)
	    {
		if (!isAllowed(req, res))
			return;

		std::string url = req.matches[1];
		auto data = resourceFile(":/" + url);
		if (data.ptr)
			res.set_content((char*)data.ptr.get(), data.length, getMimeType(url).c_str());
		else
		{
			res.set_content("404 not found", "text/html");
			res.status = 404;
			return;
		} });

	server->Get(R"(/(/?.*))", [](const httplib::Request& req, httplib::Response& res)   // (.*)
	    {
		if (!isAllowed(req, res))
			return;

		std::string url = req.matches[1];

		auto data = resourceFile(":/services/" + url);
		if (data.ptr)
			res.set_content((char*)data.ptr.get(), data.length, getMimeType(url).c_str());
		else 
		{
			res.set_content("404 not found", "text/html");
			res.status = 404;
			return;
		} });
}

void registerRoutes(httplib::Server& server)
{
	registerHomeRoutes(&server);
	HttpFileApi::registerRoutes(&server, isAllowed);
	registerResourceRoutes(&server);
}

std::vector<HttpFileApi::Root> HttpFileApi::getRoots() { return { { "bios", "BIOS", rootFolder } }; }
std::string rootFolder;
}   // namespace OldWebServer
