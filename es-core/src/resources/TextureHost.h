#pragma once
#ifndef ES_CORE_RESOURCES_TEXTURE_HOST_H
#define ES_CORE_RESOURCES_TEXTURE_HOST_H

#include "es_rust_textures.h"

// What the pictures (es-utils/src/texture_store) ask of ES.
namespace TextureHost
{
	EsTextures* open();

	// The libraries that read them, called in any thread
	void decode(EsText file, int32_t index, EsPictureLimit limit, EsReadPicture* out) noexcept;
	void free(uint8_t* pixels) noexcept;
	bool draw(char* file, void* context, EsChooseDrawing choose) noexcept;
	bool saveVideoPicture(EsText video, EsText to) noexcept;
}   // namespace TextureHost

#endif   // ES_CORE_RESOURCES_TEXTURE_HOST_H
