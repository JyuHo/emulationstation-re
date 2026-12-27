#include "versus/VersusHttp.h"

#include "HttpReq.h"
#include "Log.h"
#include "versus/VersusServerAddress.h"

#include <chrono>
#include <thread>

namespace
{
	// No cookies, and the certificate of the server is always checked
	HttpReqOptions safeOptions()
	{
		HttpReqOptions options;
		options.useCookieManager = false;
		options.verifySsl = true;
		options.connectTimeout = 5000L;
		options.userAgent = "EmulationStation-RE";
		return options;
	}

	long number(HttpReq::Status status)
	{
		return status == HttpReq::REQ_403_BADLOGIN ? 403 : (status == HttpReq::REQ_429_TOOMANYREQUESTS ? 429 : 0);
	}
}   // namespace

std::string VersusHttp::ask(const std::string& path, const std::string& body, const std::function<bool()>& isCancelled, std::string& error)
{
	constexpr auto patience = std::chrono::seconds(40);   // the server waits up to twenty before it answers

	const auto sent = post(path, body);
	HttpReq& request = *sent;
	const auto end = std::chrono::steady_clock::now() + patience;
	while (request.status() == HttpReq::REQ_IN_PROGRESS && std::chrono::steady_clock::now() < end && !isCancelled())
		std::this_thread::sleep_for(std::chrono::milliseconds(20));

	if (request.status() == HttpReq::REQ_SUCCESS)
		return request.getContent();
	if (!isCancelled())
	{
		error = VersusServerAddress::explain(number(request.status()));
		LOG(LogWarning) << "Versus: " << path << ": " << static_cast<int>(request.status()) << " " << request.getErrorMsg();
	}
	return "";
}

std::unique_ptr<HttpReq> VersusHttp::post(const std::string& path, const std::string& body)
{
	HttpReqOptions options = safeOptions();
	options.customHeaders.push_back("Content-Type: application/json");
	options.dataToPost = body;
	return std::make_unique<HttpReq>(VersusServerAddress::page() + path, &options);
}

std::unique_ptr<HttpReq> VersusHttp::get(const std::string& path)
{
	HttpReqOptions options = safeOptions();
	return std::make_unique<HttpReq>(VersusServerAddress::page() + path, &options);
}
