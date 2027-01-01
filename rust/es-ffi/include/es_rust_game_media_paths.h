#pragma once
#ifndef ES_RUST_GAME_MEDIA_PATHS_H
#define ES_RUST_GAME_MEDIA_PATHS_H

// The media paths of a game (es-utils/src/game_media_paths.rs): the fallback chain of image, thumbnail, video
// and marquee, the picture of the image viewer, hasAnyMedia/getFileMedias and the media of the parent version.
// C++ keeps FileData, its metadata and its files; Rust decides through this host. `id` is a MetaDataId.

#include "es_rust_text.h"

extern "C"
{
	struct EsGameMediaPathsHost
	{
		void* context;

		bool (*localArt)(void* context);
		void (*metadata)(void* context, void* file, uint8_t id, void* out, EsAppend append);
		void (*setMetadata)(void* context, void* file, uint8_t id, EsText value);
		void (*displayName)(void* context, void* file, void* out, EsAppend append);
		// False when the file has no environment, else gives its start path.
		bool (*startPath)(void* context, void* file, void* out, EsAppend append);
		bool (*exists)(void* context, EsText path);
		uint8_t (*fileType)(void* context, void* file);   // FileType
		void (*filePath)(void* context, void* file, void* out, EsAppend append);
		void (*systemName)(void* context, void* file, void* out, EsAppend append);
		void* (*system)(void* context, void* file);   // FileData::getSystem(), or null
		bool (*hasPlatformImageViewer)(void* context, void* system);
		size_t (*folderChildCount)(void* context, void* folder);
		void* (*folderFirstChild)(void* context, void* folder);   // null when there is none
		void* (*sourceFile)(void* context, void* file);           // getSourceFileData(), or null
		void* (*parentGame)(void* context, void* file);           // getParentGame(), or null
		bool (*drawsBooks)(void* context);                        // IPdfHandler::instance != nullptr
		bool (*resourceExists)(void* context, EsText picture);
	};

	void es_game_viewed_file(const EsGameMediaPathsHost* host, EsText file, bool isThumbnail, void* out, EsAppend append);
	void es_game_local_art(const EsGameMediaPathsHost* host, void* file, EsText kind, void* out, EsAppend append);
	void es_game_thumbnail_path(const EsGameMediaPathsHost* host, void* file, bool fallbackWithImage, void* out, EsAppend append);
	void es_game_image_path(const EsGameMediaPathsHost* host, void* file, void* out, EsAppend append);
	void es_game_video_path(const EsGameMediaPathsHost* host, void* file, void* out, EsAppend append);
	void es_game_marquee_path(const EsGameMediaPathsHost* host, void* file, void* out, EsAppend append);
	bool es_game_has_any_media(const EsGameMediaPathsHost* host, void* file);
	// Each picture given to `add`.
	void es_game_file_medias(const EsGameMediaPathsHost* host, void* file, void* out, EsAppend add);
}

#endif   // ES_RUST_GAME_MEDIA_PATHS_H
