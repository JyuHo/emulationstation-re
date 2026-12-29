#pragma once
#ifndef ES_RUST_RESOURCE_MANAGER_H
#define ES_RUST_RESOURCE_MANAGER_H

// Part of es_rust.h: the folders of the resources and the files of ES (es-utils/src/resource_manager.rs).

#include "es_rust_text.h"

extern "C"
{
	enum class EsResourceLevel : uint8_t
	{
		Error,
		Debug
	};
	// What the manager asks to the rest of ES. The functions do not throw, and only use the texts during the call
	struct EsResourceHost
	{
		void* context;
		void (*themeSet)(void* context, void* out, EsAppend append);
		void (*userThemesPath)(void* context, void* out, EsAppend append);
		void (*themesPath)(void* context, void* out, EsAppend append);
		void (*dataPath)(void* context, void* out, EsAppend append);
		void (*emulationStationPath)(void* context, void* out, EsAppend append);
		void (*exePath)(void* context, void* out, EsAppend append);
		void (*systemDataPaths)(void* context, void* out, EsAppend add);   // one path at a time
		void (*cwdPath)(void* context, void* out, EsAppend append);
		bool (*isDirectory)(void* context, EsText path);
		bool (*exists)(void* context, EsText path);
		void (*canonicalPath)(void* context, EsText path, void* out, EsAppend append);
		// The whole file. False and the reason through `error` if it cannot be opened
		bool (*readFile)(void* context, EsText path, void* out, EsAppend append, void* error, EsAppend appendError);
		void (*log)(void* context, EsResourceLevel level, EsText text);
	};
	struct EsResourceManager;
	EsResourceManager* es_resource_manager_new();
	void es_resource_manager_free(EsResourceManager* manager);
	// Gives the folders where the resources are looked for, in order
	void es_resource_manager_paths(const EsResourceManager* manager, const EsResourceHost* host, void* out, EsAppend add);
	// Gives the file of a `:/` path, or the path unchanged
	void es_resource_manager_path(const EsResourceManager* manager, const EsResourceHost* host, EsText path, void* out, EsAppend append);
	bool es_resource_manager_file_exists(const EsResourceManager* manager, const EsResourceHost* host, EsText path);
	// Gives the content of a file or of a resource. False when it is not there or cannot be opened
	bool es_resource_manager_file_data(const EsResourceManager* manager, const EsResourceHost* host, EsText path, void* out, EsAppend append);
}

#endif   // ES_RUST_RESOURCE_MANAGER_H
