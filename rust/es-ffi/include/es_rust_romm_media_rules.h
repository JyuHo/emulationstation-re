#pragma once
#ifndef ES_RUST_ROMM_MEDIA_RULES_H
#define ES_RUST_ROMM_MEDIA_RULES_H

// The rules of the on-demand media cache of RomM and of the media downloads of a synchronization
// (es-utils, romm_media_cache.rs and romm_media_worker.rs).

#include "es_rust_text.h"

extern "C"
{
	size_t es_romm_media_demand_limit();

	// Gives the order of the queue once path is requested: true for the new request, false with the place of an
	// older request of paths to keep after it
	void es_romm_media_demand_order(EsTexts paths, EsText path, void* out, void (*add)(void* out, bool isNew, size_t place));

	// What a fetched media fills: 0 nothing, 1 the image shown, 2 the field of its media
	uint8_t es_romm_media_apply_target(int32_t kind, int32_t imageIndex, bool imageOnly, bool hasImage);

	// What the on-demand worker does with a type: 0 stop, 1 skip (already cached), 2 download
	uint8_t es_romm_media_worker_step(bool stopped, bool fileExists);
	// Whether the worker keeps a queued request: server usable and still the one of the request
	bool es_romm_media_worker_accepts_request(bool usable, EsText configuredBaseUrl, EsText requestBaseUrl);
	// Whether a download refreshes the game: success, or failure with another run's file in place
	bool es_romm_media_worker_result(bool ok, bool fileExists);

	// What a synchronization does with a media job: 0 stop the rest, 1 skip, 2 download
	uint8_t es_romm_sync_media_start(bool cancelled, bool fetches, uint64_t projected, uint64_t admit);
	// Whether the downloaded count is shown in the status: first, every tenth, last
	bool es_romm_sync_media_progress(int32_t done, int32_t total);
	// The number of failures that stops the remaining downloads when nothing was fetched
	int32_t es_romm_sync_media_failure_limit();
	// Whether the failures reached the limit while nothing was fetched yet
	bool es_romm_sync_media_failures_stop(int32_t failures, int32_t fetched);
	// Whether a run that fetched medias marks the changes and notifies the player
	bool es_romm_sync_media_notifies(int32_t fetched);
}

#endif   // ES_RUST_ROMM_MEDIA_RULES_H
