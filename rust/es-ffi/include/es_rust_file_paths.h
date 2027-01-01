#pragma once
#ifndef ES_RUST_FILE_PATHS_H
#define ES_RUST_FILE_PATHS_H

// Paths and names of files (es-utils/src/file_paths.rs).
// C++ gives its files, folders and systems through EsFilePathsHost; Rust decides the breadcrumb,
// the configuration name, the path fallback, the display name and the name. Handles are opaque to
// Rust and are passed back unchanged.

#include "es_rust_text.h"

extern "C"
{
	// What the rules need from C++. A callback only uses its handles during the call and appends its
	// text before returning; it keeps neither `out` nor `append`. A text passed in is only valid
	// during the call. The functions copy their result to `append` before returning, so C++ never
	// keeps a pointer given by Rust.
	struct EsFilePathsHost
	{
		void* context;   // given back to every callback

		// The tree and its systems. Null means that there is no parent, folder or system.
		void* (*parent)(void* context, void* file);          // FolderData*, or null
		void* (*system)(void* context, void* file);          // SystemData*, or null
		void* (*sourceSystem)(void* context, void* file);    // getSourceFileData()->getSystem(), or null
		void* (*rootFolder)(void* context, void* system);    // FolderData*, or null
		void* (*parentGroup)(void* context, void* system);   // SystemData*, or null

		// Texts of files and systems
		void (*name)(void* context, void* file, void* out, EsAppend append);        // virtual getName()
		void (*path)(void* context, void* file, void* out, EsAppend append);        // getPath()
		void (*ownPath)(void* context, void* file, void* out, EsAppend append);     // the path in the tree
		void (*startPath)(void* context, void* file, void* out, EsAppend append);   // getSystemEnvData()->mStartPath
		void (*systemName)(void* context, void* system, void* out, EsAppend append);
		void (*collectionBundleName)(void* context, void* out, EsAppend append);   // the custom collections bundle
		void (*metadataName)(void* context, void* file, void* out, EsAppend append);
		void (*displayName)(void* context, void* file, void* out, EsAppend append);   // virtual getDisplayName()
		void (*mameRealName)(void* context, EsText stem, void* out, EsAppend append);

		// What a file or a system is
		bool (*isGame)(void* context, void* file);   // getType() == GAME
		bool (*isCollection)(void* context, void* system);
		bool (*isGroupChild)(void* context, void* system);       // isGroupChildSystem()
		bool (*isArcadeOrNeoGeo)(void* context, void* system);   // hasPlatformId(ARCADE | NEOGEO)
		bool (*showFilenames)(void* context, void* system);      // getShowFilenames()
	};

	// The breadcrumb of a file. Texts are given to `append(out, ...)`.
	void es_file_breadcrumb_path(const EsFilePathsHost* host, void* file, void* out, EsAppend append);

	// The name of a file in the settings: `<system>["<file name without = and #>"]`.
	void es_file_configuration_name(const EsFilePathsHost* host, void* file, void* out, EsAppend append);

	// The path of a file, or the start path of its system when it has no path of its own.
	void es_file_path(const EsFilePathsHost* host, void* file, void* out, EsAppend append);

	// The display name that getDisplayName() caches for a file.
	void es_file_display_name(const EsFilePathsHost* host, void* file, void* out, EsAppend append);

	// The name that getName() gives: the display name or the metadata name.
	void es_file_name(const EsFilePathsHost* host, void* file, void* out, EsAppend append);
}

#endif   // ES_RUST_FILE_PATHS_H
