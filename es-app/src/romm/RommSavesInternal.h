#pragma once
#ifndef ES_APP_ROMM_ROMM_SAVES_INTERNAL_H
#define ES_APP_ROMM_ROMM_SAVES_INTERNAL_H

#include "romm/RommSaves.h"

#include <atomic>
#include <cstddef>
#include <ctime>
#include <mutex>
#include <string>
#include <vector>

namespace Romm
{
	class RommClient;

	// One save or state of the game as it exists on this device, with the hash and date sent to the
	// server. Battery saves are the files of the save folder, the others are the state slots.
	struct LocalRef
	{
		bool battery = false;
		std::string slot;
		std::string fileName;
		std::string emulator;
		std::string hash;
		std::string updatedAt;
		long long size = 0;
		std::string path;         // state file
		std::string screenshot;   // state screenshot
	};

	// Shared by the save synchronization files: cancellation, the pending conflict count, and the
	// helpers that prepare, transfer and delete one save slot.
	namespace SaveDetail
	{
		// Slot names of the server protocol and the size of one negotiation batch.
		constexpr char BATTERY_SLOT[] = "battery";
		constexpr char STATE_SLOT[] = "state-";
		constexpr size_t MAX_ROMS = 500;

		extern std::atomic<bool> cancel;
		extern std::mutex syncMutex;
		extern std::atomic<size_t> pendingConflicts;

		void setStatus(const std::string& status);
		std::string emulatorOf(const SaveJob& job);

		std::string isoUtc(time_t t);
		std::string fileIso(const std::string& path);
		std::string md5Bytes(const std::string& bytes);

		bool makeRefs(const SaveJob& job, std::vector<LocalRef>& refs, std::string& error);
		const LocalRef* findRef(const std::vector<LocalRef>& refs, const std::string& slot);
		bool canPlace(const SaveJob& job, const std::string& slot);

		std::string stateTarget(const SaveJob& job, const std::string& slot);
		bool backupLocal(const SaveJob& job, const LocalRef& ref, std::string& error);

		enum class UploadResult
		{
			Done,
			Refused,   // the server got a newer save since the last synchronization of this device
			Failed
		};
		// overwrite: the player keeps the local save, even if the server has a newer one
		UploadResult uploadSave(RommClient& client, const SaveJob& job, const LocalRef& ref, long long sessionId, bool overwrite);
		bool downloadSave(RommClient& client, const SaveJob& job, const std::vector<LocalRef>& refs,
		    const std::string& slot, long long saveId, const std::string& fileName, long long sessionId, std::string& error);
		bool deleteLocal(const SaveJob& job, const std::vector<LocalRef>& refs, const std::string& slot, std::string& error);

		bool completeSession(RommClient& client, long long sessionId, int completed, int failed);
		void refreshSaveStates();
	}   // namespace SaveDetail
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SAVES_INTERNAL_H
