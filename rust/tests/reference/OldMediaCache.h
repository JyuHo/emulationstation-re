#pragma once
#ifndef ES_REFERENCE_OLD_MEDIA_CACHE_H
#define ES_REFERENCE_OLD_MEDIA_CACHE_H

#include "es_rust.h"

#include <string>
#include <vector>

// The C++ code that es-utils/src/romm_media_cache.rs replaced. It receives the files and the settings, and gives places.
namespace OldRomm
{
	struct MediaPlan
	{
		std::vector<size_t> download;
		std::vector<size_t> evict;
		unsigned long long limit = 0;
		unsigned long long admit = 0;
		unsigned long long usage = 0;
	};

	int mediaTier(int kind, int image);
	unsigned long long mediaCacheLimit(const std::string& cacheSize, const EsRommDisk* disk, unsigned long long usageNow);
	MediaPlan planMediaCache(const std::vector<EsRommMedia>& medias, const std::vector<EsRommCachedMedia>& files, int image, const std::string& setting, const EsRommDisk* disk);
}   // namespace OldRomm

#endif   // ES_REFERENCE_OLD_MEDIA_CACHE_H
