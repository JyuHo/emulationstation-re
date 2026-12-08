// Write routes of the file manager API: upload, folder creation, rename and delete. Uploads are
// written to a partial file and renamed, so an interrupted transfer never leaves a half file.
#include "HttpFileApi.h"
#include "HttpFileApiInternal.h"

// This second copy of httplib.h gets another name for base64_encode, or the link has a duplicate symbol.
#define base64_encode httpFileApiWrite_base64_encode
#include "httplib.h"
#undef base64_encode

#include "HttpFileAccess.h"
#include "Log.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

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
