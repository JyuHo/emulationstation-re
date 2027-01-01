#include "versus/VersusServerAddress.h"

#include "SystemConf.h"
#include "es_rust_versus_app.h"
#include "utils/RustText.h"
#include "versus/VersusAppText.h"

std::string VersusServerAddress::page()
{
	const std::string chosen = SystemConf::getInstance()->get("global.versus.server");
	std::string result;
	es_versus_server_page(Utils::RustText::view(chosen), &result, Utils::RustText::append);
	return result;
}

// "http" is also the start of "https"
std::string VersusServerAddress::socket()
{
	const std::string address = page();
	std::string result;
	es_versus_server_socket(Utils::RustText::view(address), &result, Utils::RustText::append);
	return result;
}

std::string VersusServerAddress::explain(long status)
{
	return versusAppText(es_versus_server_explain(static_cast<int64_t>(status)));
}
