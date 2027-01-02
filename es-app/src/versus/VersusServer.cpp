#include "versus/VersusServer.h"

#include "HttpReq.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "versus/VersusHttp.h"

using namespace Utils;

std::unique_ptr<HttpReq> VersusServer::askPlayers()
{
	return VersusHttp::get("/v1/players");
}

void VersusServer::forget(const std::string& key, std::string& error)
{
	std::string request;
	es_online_forget(RustText::view(key), &request, RustText::append);
	VersusHttp::ask("/v1/forget", request, []
	    { return false; }, error);
}

void VersusServer::replace(const std::string& key, const std::string& next, std::string& error)
{
	std::string request;
	es_online_replace(RustText::view(key), RustText::view(next), &request, RustText::append);
	VersusHttp::ask("/v1/replace", request, []
	    { return false; }, error);
}
