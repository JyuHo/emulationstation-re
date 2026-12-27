// Resource routes of the web server: any file under resources, then any file of the services
// directory. The second route is the catch-all of the server and must stay registered last.
#include "services/HttpServerThreadInternal.h"

#include "resources/ResourceManager.h"
#include "utils/StringUtil.h"

#define base64_encode httpServerThreadResources_base64_encode
#include "httplib.h"
#undef base64_encode

#include <algorithm>
#include <string>

// Gives a file of a folder of the resources. A ".." would leave that folder, and give any file of the user.
static void giveFile(const std::string& folder, const httplib::Request& req, httplib::Response& res)
{
	if (!isAllowed(req, res))
		return;

	const std::string name = req.matches[1];
	const auto parts = Utils::String::split(name, '/');
	if (std::find(parts.cbegin(), parts.cend(), "..") == parts.cend())
	{
		const auto data = ResourceManager::getInstance()->getFileData(folder + name);
		if (data.ptr)
		{
			res.set_content(reinterpret_cast<const char*>(data.ptr.get()), data.length, HttpServerThread::getMimeType(name).c_str());
			return;
		}
	}

	res.set_content("404 not found", "text/html");
	res.status = 404;
}

void registerResourceRoutes(httplib::Server* server)
{
	server->Get(R"(/resources/(/?.*))", [](const httplib::Request& req, httplib::Response& res)
	    { giveFile(":/", req, res); });

	server->Get(R"(/(/?.*))", [](const httplib::Request& req, httplib::Response& res)
	    { giveFile(":/services/", req, res); });
}
