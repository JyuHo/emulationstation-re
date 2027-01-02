#pragma once
#ifndef ES_RUST_ROMM_SERVER_H
#define ES_RUST_ROMM_SERVER_H

#include "es_rust_romm_client.h"
#include "es_rust_romm_page.h"
#include "es_rust_text.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

// The requests to a RomM server, the settings of the player, the pairing of this device and the play sessions (es-utils,
// romm_server.rs, romm_account.rs and romm_sessions.rs)
extern "C"
{
	struct EsRommDisk;
	struct EsRommSaveGame;

	// The rest of ES. Any thread can call it. It must not throw, and is never deleted
	struct EsRommHost
	{
		void (*log)(uint8_t level, EsText text);   // a LogLevel
		void (*setting)(EsText name, void* out, EsAppend append);
		bool (*isOn)(EsText name);
		void (*folder)(void* out, EsAppend append);   // for the files of RomM
		void (*deviceName)(void* out, EsAppend append);
		void (*version)(void* out, EsAppend append);
		bool (*usesFileCache)();
		void (*translate)(EsText text, void* out, EsAppend append);
		void (*notify)(EsText text);   // shows it above the pages
		void (*syncSaves)();           // starts, and does not wait
		void (*lowerPriority)();       // of the thread that calls
		void (*cacheFolder)(void* out, EsAppend append);
		bool (*space)(EsText folder, EsRommDisk* disk);   // false if it is not known
		void (*localTime)(void* out, EsAppend append);    // as 2026-12-31 10:00:05
		void (*biosFolder)(void* out, EsAppend append);
		void (*savesFolder)(void* out, EsAppend append);
		void (*gamesWithSaves)(void* out, void (*give)(void* out, const EsRommSaveGame* game));   // the ones that are on the server too
		void (*refreshStates)();                                                                  // the files of the saved states changed
		void (*collectionsFolder)(void* out, EsAppend append);
		void (*shownCollections)(void* out, EsAppend append);   // their names, separated by commas
		void (*showCollections)(EsText names);
		void (*gameLine)(EsText path, void* out, EsAppend append);   // in the file of a collection
		void (*showMedia)(EsText game, int32_t media, EsText file, int32_t image);   // it was downloaded. image: the one that the lists show, or -1
		bool hasPackages;                                 // ES can install the ones of the games, as on Batocera
	};

	struct EsRommRequest
	{
		EsText server;   // as es_romm_server writes it
		EsText token;
		EsText path;
		EsText file;   // where to write the answer, or nothing to have it
		EsText content;
		EsText contentType;
		int32_t timeout;   // in seconds, or 0 for the usual one
		bool allowSelfSigned;
		bool isPosted;
		bool isQuiet;   // an error is an expected answer
	};
	struct EsRommReply
	{
		int32_t status;   // the one of the server, 3 or 4 when it was not reached, or -1 when the request was stopped
		bool isCancelled;
		EsText body;   // the answer, or what is wrong
	};
	// Waits for the end. cancel and follow can be null
	void es_romm_send(const EsRommHost* host, const EsRommRequest* request, const std::atomic<bool>* cancel, void* follower, void (*follow)(void* follower, int32_t percent, int64_t bytes), void* out, void (*set)(void* out, const EsRommReply* reply));

	struct EsRommCredentials
	{
		EsText server;
		EsText token;
		EsText tokenExpiresAt;
		EsText username;
		EsText deviceId;
		EsText clientDeviceId;
		EsText scopes;
	};
	struct EsRommSettings
	{
		EsText url;
		EsText image;
		EsText cacheSize;
		EsTexts syncMedia;
		EsTexts withRomMedia;
		EsTexts hiddenSystems;
		EsTexts collections;
		EsRommCredentials credentials;
		bool isEnabled;
		bool allowSelfSigned;
		bool syncFavorites;
		bool syncPlaySessions;
		bool syncSaves;
	};
	void es_romm_settings_load(const EsRommHost* host, void* out, void (*set)(void* out, const EsRommSettings* settings));
	bool es_romm_credentials_save(const EsRommHost* host, const EsRommCredentials* credentials);
	void es_romm_credentials_clear(const EsRommHost* host, bool keepsDevice);

	struct EsRommServer
	{
		EsText version;
		EsText error;
		bool isReachable;
		bool canPair;   // from its own page
	};
	void es_romm_probe(const EsRommHost* host, EsText url, bool allowSelfSigned, const std::atomic<bool>* cancel, void* out, void (*set)(void* out, const EsRommServer* server));

	// The server that this device is being paired with
	struct EsRommAccount
	{
		const EsRommHost* host;
		EsText url;
		EsRommCredentials credentials;
		bool allowSelfSigned;
		const std::atomic<bool>* cancel;   // can be null
		void* out;
		void (*set)(void* out, const EsRommCredentials* credentials);   // called at the end: they can have changed
	};
	bool es_romm_pairing_start(const EsRommAccount* account, void* out, void (*set)(void* out, const EsRommInvitation* invitation), void* error, EsAppend append);
	EsRommAnswer es_romm_pairing_poll(const EsRommAccount* account, EsText deviceCode, void* error, EsAppend append);
	bool es_romm_pairing_exchange(const EsRommAccount* account, EsText code, void* error, EsAppend append);

	// The times are in seconds since 1970
	void es_romm_play_sessions_record(const EsRommHost* host, EsText game, int64_t start, int64_t end);
	void es_romm_play_sessions_flush(const EsRommHost* host);
	void es_romm_play_sessions_flush_in_background(const EsRommHost* host);
	void es_romm_play_sessions_stop();
	size_t es_romm_play_sessions_pending(const EsRommHost* host);
	bool es_romm_play_sessions_refused();   // the device must be paired again
}

#endif   // ES_RUST_ROMM_SERVER_H
