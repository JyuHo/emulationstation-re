#pragma once
#ifndef ES_RUST_DOWNLOADS_H
#define ES_RUST_DOWNLOADS_H

// The downloads of the updates, the themes and the emulators (es-utils/src/downloads.rs).

#include "es_rust.h"

extern "C"
{
	enum class EsWebLevel : uint8_t
	{
		Error,
		Warning,
		Info,
	};

	struct EsMoved
	{
		int32_t percent;    // -1 when the server does not tell the size
		int64_t position;   // the bytes that were received, or -1
	};
	typedef void (*EsFollow)(void* follower, EsMoved moved);

	// The requests that Rust makes. The functions never throw, and copy the texts that they keep
	struct EsWeb
	{
		void* context;
		// Gives the answer, or false and what is wrong
		bool (*read)(void* context, EsText address, void* out, EsAppend append);
		// Writes the answer in a file, and calls `follow` as it goes on. If it fails, false and what is wrong
		bool (*save)(void* context, EsText address, EsText file, void* follower, EsFollow follow, void* error, EsAppend append);
		void (*log)(void* context, EsWebLevel level, EsText text);
	};

	struct EsDownload
	{
		EsText address;
		EsText file;
		EsText label;   // what the user sees while it goes on
		int64_t size;   // about how many bytes, if it is known, or 0
	};

	// `report` receives the label, then the same with a percentage
	bool es_download(const EsWeb* web, const EsDownload* what, void* out, EsAppend report, void* error, EsAppend append);
	bool es_download_repository(const EsWeb* web, EsText branch, const EsDownload* what, void* out, EsAppend report);
	void es_repository_branch(const EsWeb* web, EsText address, void* out, EsAppend append);

	// The latest release of a channel, or what is wrong. `releases`: their page on GitHub
	bool es_release_find(const EsWeb* web, EsText releases, bool isBeta, const EsReleaseReader* reader);

	struct EsThemeOfList
	{
		EsText name;
		EsText address;
		EsText author;
		EsText date;
		EsText image;
		int32_t upToDate;
		int32_t size;   // in megabytes
	};
	void es_theme_list(EsText json, EsText address, void* out, void (*add)(void* out, const EsThemeOfList* theme));
}

#endif   // ES_RUST_DOWNLOADS_H
