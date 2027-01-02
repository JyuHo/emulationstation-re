#include "versus/VersusServerAddress.h"

#include "SystemConf.h"
#include "es_rust_versus_app.h"
#include "utils/RustText.h"

std::string VersusServerAddress::page()
{
	const std::string chosen = SystemConf::getInstance()->get("global.versus.server");
	std::string result;
	es_versus_server_page(Utils::RustText::view(chosen), &result, Utils::RustText::append);
	return result;
}
