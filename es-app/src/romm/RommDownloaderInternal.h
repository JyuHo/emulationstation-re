#pragma once
#ifndef ES_APP_ROMM_ROMM_DOWNLOADER_INTERNAL_H
#define ES_APP_ROMM_ROMM_DOWNLOADER_INTERNAL_H

#include <string>

namespace Romm
{
	struct HttpResult;

	// Fills `error` from a failed request, as the downloader reports it: cancelled, refused or failed.
	// Always false, so that a caller can `return setDownloadError(res, error);`
	bool setDownloadError(const HttpResult& result, std::string& error);
}   // namespace Romm

#endif
