#pragma once
#ifndef ES_RUST_ROMM_PAGE_H
#define ES_RUST_ROMM_PAGE_H

#include "es_rust_settings_page.h"

// What the pages and the windows of RomM say, and how a device is paired (es-utils, romm_medias.rs and romm_page.rs)
extern "C"
{
	struct EsRommMediaInfo   // the texts are constants
	{
		EsText key;
		EsRowLabel label;
		int32_t field;   // MetaDataId
		EsText folder;
		EsText oldSetting;
		EsText suffix;
		bool isImageOnly;
		bool canBeImage;
	};
	void es_romm_medias(void* context, void (*add)(void* context, const EsRommMediaInfo* info));   // in the order of Romm::Media

	EsRowLabel es_romm_about_play_time(EsText scopes, bool isRefused);   // scopes: what the server allows
	EsRowLabel es_romm_about_saves(EsText scopes);
	size_t es_romm_count_games(EsText library);   // the content of the file of a system
	void es_romm_cache_use(uint64_t used, uint64_t limit, void* out, EsAppend append);   // UINT64_MAX: no limit
	void es_romm_short_name(EsText name, size_t longest, void* out, EsAppend append);
	void es_romm_progress(EsText name, int32_t percent, uint64_t bytes, uint64_t expected, void* out, EsAppend append);   // follows "DOWNLOADING FROM ROMM"

	enum class EsRommAnswer : uint8_t   // in the order of Romm::PollState
	{
		Pending,
		SlowDown,
		Denied,
		Expired,
		Approved,
		Failed,
	};
	enum class EsRommPairing : uint8_t
	{
		Waits,   // the server is asked again
		Paired,
		Denied,
		Expired,
		Failed,
	};
	struct EsRommPace
	{
		int32_t interval;   // in seconds
		int32_t errorsInARow;
	};
	EsRommPairing es_romm_pairing_follow(EsRommPace* pace, EsRommAnswer answer);
}

#endif   // ES_RUST_ROMM_PAGE_H
