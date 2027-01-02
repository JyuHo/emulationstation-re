#pragma once
#ifndef ES_APP_VERSUS_VERSUS_HTTP_H
#define ES_APP_VERSUS_VERSUS_HTTP_H

#include <functional>
#include <memory>
#include <string>

class HttpReq;

// The requests to the matchmaking server: the official one, or the one of "global.versus.server"
namespace VersusHttp
{
	// Sends a text and waits for the answer. Empty with the reason in "error", or when the player gave up.
	std::string ask(const std::string& path, const std::string& body, const std::function<bool()>& isCancelled, std::string& error);

	// Does not wait
	std::unique_ptr<HttpReq> get(const std::string& path);
	std::unique_ptr<HttpReq> post(const std::string& path, const std::string& body);
}   // namespace VersusHttp

#endif   // ES_APP_VERSUS_VERSUS_HTTP_H
