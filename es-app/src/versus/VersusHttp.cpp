#include "versus/VersusHttp.h"

#include "HttpReq.h"
#include "es_rust_online_play.h"
#include "utils/RustText.h"
#include "versus/OnlinePlayHost.h"
#include "versus/VersusProgress.h"
#include "versus/VersusServerAddress.h"

using Utils::RustText::view;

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
}   // namespace

std::string VersusHttp::ask(const std::string& path, const std::string& body, const std::function<bool()>& isCancelled, std::string& error)
{
	std::string answer, reason;
	const VersusProgress progress{ isCancelled, [](const std::string&) {} };
	const EsVersusProgress page = progress.forRust();
	es_versus_ask(OnlinePlayHost::get(), view(path), view(body), &page, &answer, &reason, Utils::RustText::append);
	if (!reason.empty())
		error = reason;
	return answer;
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
