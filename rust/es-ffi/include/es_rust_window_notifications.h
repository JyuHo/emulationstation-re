#pragma once
#ifndef ES_RUST_WINDOW_NOTIFICATIONS_H
#define ES_RUST_WINDOW_NOTIFICATIONS_H

// Part of es_rust.h: the notifications of the window (es-utils/src/window_notifications.rs), see WindowNotifications.cpp.

#include "es_rust_notifications.h"

extern "C"
{
	struct EsWindowNotifications;   // the queue, the popups and the downloads of a window

	// What a change of the notifications asks C++ to do. C++ keeps the components, the power saver and the audio.
	enum EsWindowNotificationActionKind : uint8_t
	{
		ES_WINDOW_NOTIFICATION_PAUSE_POWER = 0,
		ES_WINDOW_NOTIFICATION_RESUME_POWER = 1,
		ES_WINDOW_NOTIFICATION_CREATE_POPUP = 2,
		ES_WINDOW_NOTIFICATION_REMOVE_POPUP = 3,
		ES_WINDOW_NOTIFICATION_LAYOUT_POPUPS = 4,
		ES_WINDOW_NOTIFICATION_REMOVE_ASYNC = 5,
		ES_WINDOW_NOTIFICATION_RESET_SONG_TITLE_CHANGED = 6,
	};
	struct EsWindowNotificationAction
	{
		EsWindowNotificationActionKind kind;
		size_t id;          // of a popup or of a download
		EsText message;     // of a popup: only valid during the callback
		int32_t duration;   // of a popup, in milliseconds
		bool corner;        // of a popup
	};
	typedef void (*EsWindowNotificationEmit)(void* context, const EsWindowNotificationAction* action);
	typedef EsNotificationLook (*EsWindowNotificationUpdatePopup)(void* context, size_t id, int32_t deltaTime);
	typedef bool (*EsWindowNotificationUpdateAsync)(void* context, size_t id, int32_t deltaTime);

	EsWindowNotifications* es_window_notifications_new();
	void es_window_notifications_free(EsWindowNotifications* state);

	// Queues a message. A duration that is not positive falls back to titlesSeconds
	void es_window_notifications_queue(EsWindowNotifications* state, EsText message, int32_t duration, bool corner, int32_t titlesSeconds);
	// Takes the last queued message, if any, and emits pause, creation and layout
	void es_window_notifications_process_messages(EsWindowNotifications* state, void* context, EsWindowNotificationEmit emit);
	// Deletes every popup, if any, and resumes the power saver
	void es_window_notifications_stop_popups(EsWindowNotifications* state, void* context, EsWindowNotificationEmit emit);
	// Updates each popup from the last to the first, then removes those that are finished
	void es_window_notifications_update_popups(EsWindowNotifications* state, void* context, int32_t deltaTime, EsWindowNotificationEmit emit,
	    EsWindowNotificationUpdatePopup update);
	// Replaces the song popups with the new song title, only when titles are enabled and the name is not empty
	void es_window_notifications_process_song_titles(EsWindowNotifications* state, bool songNameChanged, bool titlesEnabled, EsText songName,
	    int32_t titlesSeconds, void* context, EsWindowNotificationEmit emit);
	// Adds a download, returns its id, and pauses the power saver when it is the first one
	size_t es_window_notifications_add_async(EsWindowNotifications* state, void* context, EsWindowNotificationEmit emit);
	// Updates each download from the last to the first, then removes those that are finished
	void es_window_notifications_update_async(EsWindowNotifications* state, void* context, int32_t deltaTime, EsWindowNotificationEmit emit,
	    EsWindowNotificationUpdateAsync update);

	size_t es_window_notifications_pending_messages(const EsWindowNotifications* state);
	size_t es_window_notifications_popup_count(const EsWindowNotifications* state);
	size_t es_window_notifications_async_count(const EsWindowNotifications* state);
}

#endif   // ES_RUST_WINDOW_NOTIFICATIONS_H
