// Resource routes of the web server: any file under resources, then any file of the services
// directory. The second route is the catch-all of the server and must stay registered last.
#include "services/HttpServerThreadInternal.h"

#include "resources/ResourceManager.h"

#define base64_encode httpServerThreadResources_base64_encode
#include "httplib.h"
#undef base64_encode

#include <string>

void registerResourceRoutes(httplib::Server* server)
{
	server->Get(R"(/resources/(/?.*))", [](const httplib::Request& req, httplib::Response& res)   // (.*)
	    {
		if (!isAllowed(req, res))
			return;

		std::string url = req.matches[1];
		auto data = ResourceManager::getInstance()->getFileData(":/" + url);
		if (data.ptr)
			res.set_content((char*)data.ptr.get(), data.length, HttpServerThread::getMimeType(url).c_str());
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

		auto data = ResourceManager::getInstance()->getFileData(":/services/" + url);
		if (data.ptr)
			res.set_content((char*)data.ptr.get(), data.length, HttpServerThread::getMimeType(url).c_str());
		else 
		{
			res.set_content("404 not found", "text/html");
			res.status = 404;
			return;
		} });
}
