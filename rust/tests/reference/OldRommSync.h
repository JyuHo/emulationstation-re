#pragma once
// The C++ code that es-utils/src/romm_sync.rs replaced: parts of RommSavesSync.cpp.

#include "es_rust.h"
#include "utils/RustText.h"

#include <set>
#include <string>
#include <vector>

namespace OldRommSync
{
	struct Job
	{
		int romId = 0;
	};

	struct Ref
	{
		std::string slot;
		std::string fileName;
		std::string emulator;
		std::string hash;
		std::string updatedAt;
		long long size = 0;
	};

	enum class ConflictPolicy
	{
		Skip,
		KeepLocal,
		UseServer
	};

	namespace Json
	{
		// In Rust before this module
		inline std::string escape(const std::string& s)
		{
			std::string ret;
			es_romm_escape(Utils::RustText::view(s), &ret, Utils::RustText::append);
			return ret;
		}
	}   // namespace Json

	inline std::string request(const std::string& deviceId, const std::vector<Job>& jobs, const std::vector<std::vector<Ref>>& refs, const std::set<int>& romIds, const std::set<std::string>& emulators)
	{
		std::string body = "{\"device_id\":";
		if (deviceId.empty())
			body += "null";
		else
			body += "\"" + Json::escape(deviceId) + "\"";

		body += ",\"saves\":[";
		bool firstSave = true;
		for (size_t i = 0; i < jobs.size(); i++)
		{
			for (auto& ref : refs[i])
			{
				if (!firstSave)
					body += ',';
				firstSave = false;

				body += "{\"rom_id\":" + std::to_string(jobs[i].romId) +
				    ",\"file_name\":\"" + Json::escape(ref.fileName) + "\"" +
				    ",\"slot\":\"" + Json::escape(ref.slot) + "\"" +
				    ",\"emulator\":\"" + Json::escape(ref.emulator) + "\"" +
				    ",\"content_hash\":\"" + Json::escape(ref.hash) + "\"" +
				    ",\"updated_at\":\"" + Json::escape(ref.updatedAt) + "\"" +
				    ",\"file_size_bytes\":" + std::to_string(ref.size) + "}";
			}
		}
		body += "],\"rom_ids\":[";

		bool firstRom = true;
		for (int id : romIds)
		{
			if (!firstRom)
				body += ',';
			firstRom = false;
			body += std::to_string(id);
		}
		body += "],\"emulators\":[";

		bool firstEmulator = true;
		for (auto& emulator : emulators)
		{
			if (!firstEmulator)
				body += ',';
			firstEmulator = false;
			body += "\"" + Json::escape(emulator) + "\"";
		}
		body += "],\"restore_unlisted\":true}";

		return body;
	}

	// What the loop did, as a number of EsRommStep
	inline int step(std::string action, const std::string& slot, ConflictPolicy policy, bool hasRef, bool canPlace)
	{
		if (action == "no_op")
			return ES_ROMM_NOTHING;

		if (slot.empty())
			return ES_ROMM_ARCHIVE;

		if (action == "conflict")
		{
			if (policy == ConflictPolicy::Skip)
				return ES_ROMM_CONFLICT;

			if (policy == ConflictPolicy::KeepLocal && !hasRef)
				action = "download";   // nothing local to keep
			else
				action = policy == ConflictPolicy::UseServer ? "download" : "upload";
		}

		if ((action == "download" || action == "delete") && !canPlace)
			return ES_ROMM_NO_PLACE;

		if (action == "upload")
			return hasRef ? ES_ROMM_UPLOAD : ES_ROMM_NOTHING_TO_UPLOAD;
		else if (action == "download")
			return ES_ROMM_DOWNLOAD;
		else if (action == "delete")
			return ES_ROMM_DELETE;

		return ES_ROMM_UNKNOWN;
	}
}   // namespace OldRommSync
