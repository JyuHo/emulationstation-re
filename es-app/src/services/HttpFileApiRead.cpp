// Read routes of the file manager API: the roots, the content of a folder and the download of a
// file. Every path comes from getTarget, so it has passed the access check and stays in its root.
#include "HttpFileApi.h"
#include "HttpFileApiInternal.h"

// httplib.h defines base64_encode out of line, so that HfsDBScraper can link to the copy of HttpServerThread.cpp.
// This copy gets another name, or the link fails with a duplicate symbol.
#define base64_encode httpFileApiRead_base64_encode
#include "httplib.h"
#undef base64_encode

#include "Log.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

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

		// A provider without anything to give would cut the connection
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
