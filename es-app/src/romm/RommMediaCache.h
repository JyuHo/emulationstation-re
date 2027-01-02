#pragma once
#ifndef ES_APP_ROMM_ROMM_MEDIA_CACHE_H
#define ES_APP_ROMM_ROMM_MEDIA_CACHE_H

#include "es_rust_text.h"

#include <cstdint>
#include <string>

class FileData;

// The medias of the games that are not on this device (rust/es-utils/src/romm_demand.rs and romm_media_cache.rs)
namespace Romm
{
	// A list stopped on a game: its missing medias are downloaded in the background, then shown
	void onGameShown(FileData* game);
	void stopOnDemand();   // at the end of ES

	// The room that they take, and the most that they can take
	std::string mediaCacheText();

	// For Romm::host(): a media of this game was downloaded. image: the one that the lists show, or -1
	void showMedia(EsText game, int32_t media, EsText file, int32_t image) noexcept;
}   // namespace Romm

#endif
