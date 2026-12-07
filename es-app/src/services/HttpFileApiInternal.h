#pragma once
#ifndef ES_APP_SERVICES_HTTP_FILE_API_INTERNAL_H
#define ES_APP_SERVICES_HTTP_FILE_API_INTERNAL_H

#include "HttpFileApi.h"

#include <filesystem>
#include <functional>
#include <string>

// Shared by the three files of the file manager API: HttpFileApi.cpp keeps the roots, the access
// checks and the JSON helpers, while the read and write route files only add their handlers.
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

#endif   // ES_APP_SERVICES_HTTP_FILE_API_INTERNAL_H
