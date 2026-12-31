#pragma once
#ifndef ES_APP_ROMM_ROMM_CATALOG_CONVERT_H
#define ES_APP_ROMM_ROMM_CATALOG_CONVERT_H

#include "es_rust.h"
#include "romm/RommCatalog.h"

#include <vector>

namespace Romm
{
	// Converts the remote games between the structures of C++ and the texts of the Rust catalog.
	namespace detail
	{
		struct NativeBacking
		{
			std::vector<EsRommCatalogPart> parts;
			std::vector<EsRommCatalogMedia> medias;
			std::vector<EsText> discs;
		};

		EsRommRemoteGame nativeRemote(const RemoteGame& game, NativeBacking& backing);
		void setRemoteGameNative(void* out, const EsRommRemoteGame* from) noexcept;
	}   // namespace detail
}   // namespace Romm

#endif
