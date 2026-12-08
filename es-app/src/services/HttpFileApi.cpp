#include "HttpFileApi.h"
#include "HttpFileApiInternal.h"
#include "HttpFileAccess.h"
// httplib.h defines base64_encode out of line, so that HfsDBScraper can link to the copy of HttpServerThread.cpp.
// This second copy gets another name, or the link fails with a duplicate symbol.
#define base64_encode httpFileApi_base64_encode
#include "httplib.h"
#undef base64_encode
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "FileData.h"
#include "utils/StringUtil.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;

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

std::vector<Root> getRoots()
{
	std::vector<Root> roots;
	std::set<std::string> ids;

	auto add = [&roots, &ids](const std::string& id, const std::string& name, const std::string& path)
	{
		if (ids.find(id) != ids.cend() || !isDirectory(path))
			return;

		ids.insert(id);
		roots.push_back({ id, name, path });
	};

	std::vector<std::pair<std::string, std::string>> systems; // name, path
	std::set<std::string> parents;

	for (auto system : SystemData::sSystemVector)
	{
		if (system->isCollection() || system->isGroupSystem() || !system->isGameSystem() || system->getRootFolder() == nullptr)
			continue;

		std::string path = system->getRootFolder()->getPath();
		if (!isDirectory(path))
			continue;

		systems.push_back({ system->getName(), path });
		parents.insert(fs::path(path).lexically_normal().parent_path().string());
	}

	// All the systems in one folder (~/ROMs/nes, ~/ROMs/snes...): that folder is a root too, to create the folder of a new system
	if (parents.size() == 1)
		add("roms", "ROMs", *parents.cbegin());

	for (auto& system : systems)
		add("roms/" + system.first, "ROMs - " + system.first, system.second);

	add("bios", "BIOS", Paths::getBiosPath());
	add("saves", "Saves", Paths::getSavesPath());
	add("screenshots", "Screenshots", Paths::getScreenShotPath());
	add("config", "Configuration", Paths::getConfigPath());

	return roots;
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
