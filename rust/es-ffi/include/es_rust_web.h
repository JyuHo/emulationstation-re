#pragma once
#ifndef ES_RUST_WEB_H
#define ES_RUST_WEB_H

#include "es_rust.h"

// The web server of ES (es-utils, web_server.rs, web_site.rs and web_files.rs)
extern "C"
{
	struct EsWebServer;
	struct EsWebFolders;
	struct EsWebAnswer;

	// What the program answers, in the order of web_site.rs
	enum class EsWebPage : uint8_t
	{
		Quit,
		QuitMenu,
		Restart,
		KillEmulator,
		ReloadGames,
		Capabilities,
		Systems,
		System,
		Logo,
		Games,
		Game,
		Media,
		RunningGame,
		Achievements,
		IsIdle,
		// What follows always has a body
		SaveGame,
		SaveMedia,
		MessageBox,
		Notify,
		StorageEvent,
		Launch,
		Input,
		AddGames,
		RemoveGames,
	};

	struct EsWebAsked   // what does not apply is empty
	{
		EsText system;
		EsText game;
		EsText media;
		EsText body;
		EsText contentType;
		bool wantsPaths;   // the medias by their place on the disk
	};

	struct EsWebHost   // called by the threads of the server, but one page at a time for answer
	{
		void* context;
		bool (*isPublic)(void* context);
		void (*password)(void* context, void* out, EsAppend append);   // of the file manager
		void (*folders)(void* context, EsWebFolders* folders);
		bool (*resource)(void* context, EsText path, void* out, EsAppend append);   // false if there is no such file
		void (*answer)(void* context, EsWebPage page, const EsWebAsked* asked, EsWebAnswer* answer);
		void (*log)(void* context, bool isWarning, EsText text);
	};

	EsWebServer* es_web_start(bool isPublic, uint16_t port, const EsWebHost* host);   // null if the port is taken
	uint16_t es_web_port(const EsWebServer* server);
	void es_web_stop(EsWebServer* server);   // waits for the pages that are being answered

	void es_web_add_folder(EsWebFolders* folders, EsText id, EsText name, EsText path);   // without id: the folder of a system
	void es_web_reply(EsWebAnswer* answer, uint16_t status, EsText contentType, EsText content);
	void es_web_reply_file(EsWebAnswer* answer, EsText name, EsText content);   // the name tells the type
	bool es_web_is_idle(bool runningGameEmpty, bool scraperRunning, bool contentInstallerRunning, bool hasherRunning);
	void es_web_reply_type(EsWebAnswer* answer, uint16_t status, uint8_t kind, EsText content);   // 0 JSON, 1 HTML, 2 text
}

#endif   // ES_RUST_WEB_H
