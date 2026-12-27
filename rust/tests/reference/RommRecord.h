// The code of RomM on rapidjson, used by the parity tests only.
#pragma once

#include <stdexcept>

// An answer that is not as expected could stop the program: here it is counted
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : throw std::logic_error(#x))

#include "romm/RommSyncInternal.h"

#include <rapidjson/document.h>

namespace Romm::Old
{
	namespace Json
	{
		std::string str(const rapidjson::Value& obj, const char* key);
		long long integer(const rapidjson::Value& obj, const char* key, long long def = 0);
		double number(const rapidjson::Value& obj, const char* key, double def = 0);
		bool boolean(const rapidjson::Value& obj, const char* key, bool def = false);
		std::string join(const rapidjson::Value& obj, const char* key, const std::string& separator = ", ");
	}   // namespace Json

	extern const std::set<std::string> NOT_PLAYABLE;

	std::string normalizeUrl(const std::string& url);
	std::string escape(const std::string& s);
	long long parseIsoUtc(const std::string& iso);
	std::string formatEsDate(long long milliseconds);
	std::string coverPath(const std::string& coverUrl);
	std::string resourceKey(const std::string& url);
	std::string mediaExtension(const std::string& url, const std::string& defaultExt);

	std::string lowerExtension(const std::string& name);
	bool safeRelativePath(const std::string& path);
	bool buildMultiFile(const rapidjson::Value& rom, const rapidjson::Value& files, CatalogRecord& r,
	    const rapidjson::Value*& firstFile);
	bool buildPsn(const rapidjson::Value& rom, const rapidjson::Value& files, CatalogRecord& r,
	    const rapidjson::Value*& baseFile);
	void addSwitchAddons(const rapidjson::Value& files, CatalogRecord& r);
	bool toRecord(const rapidjson::Value& rom, const std::map<int, std::string>& mapping, CatalogRecord& r,
	    long long& updatedEpoch, const StoredMedia* stored = nullptr);
}   // namespace Romm::Old
