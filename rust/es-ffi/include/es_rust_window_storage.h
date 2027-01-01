#pragma once
#ifndef ES_RUST_WINDOW_STORAGE_H
#define ES_RUST_WINDOW_STORAGE_H

// Part of es_rust.h: the external storage requests (es-utils/src/window_storage.rs): parsing
// REQUEST_MERGE and REQUEST_FORMAT, the texts of their prompts, the queue and what each button does.
// The threads, the message boxes, ApiSystem, the notifications and the reload callback stay in C++.

#include "es_rust_text.h"

extern "C"
{
	struct EsWindowStorage;

	// A text that ES translates; the same strings as the old _("...") calls
	enum class EsStorageMessage : uint8_t
	{
		GameDriveDetected,
		Device,
		Model,
		Size,
		Mount,
		MergePrompt,
		MergeFutureBoots,
		NewDriveDetected,
		FormatPrompt,
		FormatErases,
		NotAvailable,
		NoIgnoreThisTime,
		NoIgnoreForever,
		YesMergeDrive,
		Yes,
		No,
		YesFormatMerge,
		NoIgnore,
		AreYouSure,
		MergeFailed,
		FormatFailed,
		CheckLogs,
		Ok,
		MergeRequested,
		StartingFormat,
		AddingIgnore,
		ReloadedGames,
	};
	typedef void (*EsStorageSay)(void* context, EsStorageMessage message, void* out, EsAppend append);
	struct EsStorageTexts
	{
		void* context;
		EsStorageSay say;
	};

	enum class EsStorageOperation : uint8_t
	{
		Merge,
		Format,
		Ignore,
	};

	// What a button of a prompt does
	enum class EsStorageButton : uint8_t
	{
		Dismiss,   // stop the request: ignore this time, no, ignore, or OK
		IgnoreForever,
		Merge,
		ConfirmFormat,
		Format,
	};

	enum class EsStorageStep : uint8_t
	{
		None,
		Prompt,   // message and buttons
		Start,    // notification, then the operation in the background
		Reload,   // call the reload callback, then display the notification
	};

	enum class EsStorageField : uint8_t
	{
		Message,   // of a prompt
		Notification,
		Button,       // index: the place of the button
		MountPoint,   // of a merge
		DeviceName,   // of a format
		UniqueId,     // of an ignore
	};
	// Receives each text of the reply during the call; it must copy it
	typedef void (*EsStorageGive)(void* context, EsStorageField field, size_t index, EsText text);

	struct EsStorageReply
	{
		EsStorageStep step;
		EsStorageOperation operation;   // for Start
		size_t buttonCount;             // for Prompt
		EsStorageButton buttons[3];     // what each button of a Prompt does
	};

	EsWindowStorage* es_window_storage_new();
	void es_window_storage_free(EsWindowStorage* state);
	void es_window_storage_set_reload_callback(EsWindowStorage* state, bool hasCallback);

	// line: a request line, ignored when empty
	EsStorageReply es_window_storage_process(EsWindowStorage* state, EsText line, const EsStorageTexts* texts, void* out, EsStorageGive give);
	// button: the place of the pressed button of the current prompt
	EsStorageReply es_window_storage_choose(EsWindowStorage* state, size_t button, const EsStorageTexts* texts, void* out, EsStorageGive give);
	EsStorageReply es_window_storage_merge_done(EsWindowStorage* state, bool success, const EsStorageTexts* texts, void* out, EsStorageGive give);
	EsStorageReply es_window_storage_format_done(EsWindowStorage* state, bool success, const EsStorageTexts* texts, void* out, EsStorageGive give);
	EsStorageReply es_window_storage_ignore_done(EsWindowStorage* state, const EsStorageTexts* texts, void* out, EsStorageGive give);

	bool es_window_storage_is_processing(const EsWindowStorage* state);
	size_t es_window_storage_queue_size(const EsWindowStorage* state);
	bool es_window_storage_needs_reload(const EsWindowStorage* state);
}

#endif   // ES_RUST_WINDOW_STORAGE_H
