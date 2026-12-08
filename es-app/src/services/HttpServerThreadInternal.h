#pragma once
#ifndef ES_APP_SERVICES_HTTP_SERVER_THREAD_INTERNAL_H
#define ES_APP_SERVICES_HTTP_SERVER_THREAD_INTERNAL_H

#include "HttpServerThread.h"

#include <string>

namespace httplib
{
	struct Request;
	struct Response;
}   // namespace httplib

// Route groups of the embedded web server: each file registers the routes of one area, and run()
// calls them in the order that keeps the catch-all resource route last.
bool isAllowed(const httplib::Request& req, httplib::Response& res);

void registerHomeRoutes(httplib::Server* server);
void registerSystemRoutes(httplib::Server* server, Window* window);
void registerGameRoutes(httplib::Server* server, Window* window);
void registerActionRoutes(httplib::Server* server, Window* window);
void registerGamelistRoutes(httplib::Server* server, Window* window);
void registerResourceRoutes(httplib::Server* server);

#endif   // ES_APP_SERVICES_HTTP_SERVER_THREAD_INTERNAL_H
