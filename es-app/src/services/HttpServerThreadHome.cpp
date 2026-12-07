// Home routes of the web server: the root redirect, the icon and the small built-in page that is
// served when the services index is not installed.
#include "services/HttpServerThreadInternal.h"

#include "Log.h"
#include "resources/ResourceManager.h"

#define base64_encode httpServerThreadHome_base64_encode
#include "httplib.h"
#undef base64_encode

#include <string>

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

		auto data = ResourceManager::getInstance()->getFileData(":/window_icon_256.png");
		if (data.ptr)
			res.set_content((char*)data.ptr.get(), data.length, "image/png"); });

	server->Get("/index.html", [](const httplib::Request& req, httplib::Response& res)
	    {
		if (!isAllowed(req, res))
			return;

		auto data = ResourceManager::getInstance()->getFileData(":/services/index.html");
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
