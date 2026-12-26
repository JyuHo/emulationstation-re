#include "versus/VersusServerAddress.h"

#include "LocaleES.h"
#include "SystemConf.h"

std::string VersusServerAddress::page()
{
	const std::string chosen = SystemConf::getInstance()->get("global.versus.server");
	return chosen.empty() ? "https://es-re-versus.es-versus.workers.dev" : chosen;
}

// "http" is also the start of "https"
std::string VersusServerAddress::socket()
{
	const std::string address = page();
	return address.starts_with("http") ? "ws" + address.substr(4) : address;
}

std::string VersusServerAddress::explain(long status)
{
	switch (status)
	{
	case 403:
		return _("The server refuses this address for 24 hours: it received too many requests.");
	case 429:
		return _("Too many searches. Wait a minute, then try again.");
	case 503:
		return _("The server cannot carry more matches today. Try again tomorrow.");
	default:
		return _("The server does not answer");
	}
}
