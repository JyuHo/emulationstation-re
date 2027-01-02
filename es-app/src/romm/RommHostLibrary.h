#pragma once
#ifndef ES_APP_ROMM_ROMM_HOST_LIBRARY_H
#define ES_APP_ROMM_ROMM_HOST_LIBRARY_H

#include "es_rust_romm_server.h"

#include <string>

// What the synchronization of the library needs from ES, for Romm::host()
namespace RommHostLibrary
{
	void give(const std::string& value, void* out, EsAppend append);

	void translate(EsText message, void* out, EsAppend append) noexcept;
	void notify(EsText message) noexcept;
	void cacheFolder(void* out, EsAppend append) noexcept;
	bool space(EsText folder, EsRommDisk* disk) noexcept;
	void localTime(void* out, EsAppend append) noexcept;
}   // namespace RommHostLibrary

#endif   // ES_APP_ROMM_ROMM_HOST_LIBRARY_H
