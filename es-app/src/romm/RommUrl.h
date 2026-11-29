#pragma once
#ifndef ES_APP_ROMM_ROMM_URL_H
#define ES_APP_ROMM_ROMM_URL_H

#include <string>

namespace Romm
{
	// URL without trailing slash, scheme added if missing (HTTPS by default)
	std::string normalizeUrl(const std::string& url);
}   // namespace Romm

#endif
