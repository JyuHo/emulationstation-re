#pragma once
#ifndef ES_RUST_NOTIFICATIONS_H
#define ES_RUST_NOTIFICATIONS_H

// The part of es_rust.h for the notifications of the window, see Window.h.

#include "es_rust_component.h"

#include <cstddef>
#include <cstdint>

extern "C"
{
	// How a notification is drawn now
	struct EsNotificationLook
	{
		bool isRunning;
		uint8_t opacity;
		float gone;   // from 0 to 1, how far it is gone
	};

	// The messages at the top of the screen
	int32_t es_message_duration(int32_t wanted, int32_t seconds);   // in milliseconds. "seconds" is the setting of the user
	// The component of a message. "text": its size, that receives the room it gets. "window": receives the size around it
	void es_popup_init(EsComponent* component, const int32_t (*screen)[2], int32_t duration, float (*text)[2], float (*window)[2]);
	void es_popup_place(EsComponent* component, bool isInCorner, float (*place)[2]);
	EsNotificationLook es_popup_wait(EsComponent* component, int32_t now);   // "now" in milliseconds
	EsNotificationLook es_popup_look(EsComponent* component);

	struct EsMessage
	{
		float height;
		float gone;
		bool isInCorner;   // or else in the middle
	};
	struct EsMessages
	{
		const EsMessage* items;
		size_t count;
	};
	void es_message_places(float top, EsMessages messages, float* places);   // how high each one is

	// The progress of a download, that stays until it is closed
	struct EsProgress
	{
		int32_t time;   // since it appeared or was closed. -1 to close it
		int32_t opacityAtEnd;
		bool isClosing;
		EsNotificationLook look;
	};
	void es_progress_wait(EsProgress* progress, int32_t time);

	struct EsProgressBox
	{
		float size[2];
		float moved;   // how far it has appeared, or how far it is gone if it is closing. 0 when it does not move
		bool isClosing;
	};
	struct EsProgressBoxes
	{
		const EsProgressBox* items;
		size_t count;
	};
	struct EsProgressPlace
	{
		float position[2];
		int32_t clip[4];   // the part of the screen where it is drawn: left, top, width and height
		bool hasClip;
	};
	void es_progress_places(const int32_t* screen, const int32_t* corner, EsProgressBoxes boxes, EsProgressPlace* places);

	// The volume, shown for a while when it changes
	struct EsVolume
	{
		int32_t shown;   // how long, or -1
		int32_t sinceCheck;
		int32_t level;   // -1 when it is not known
	};
	bool es_volume_wait(EsVolume* volume, int32_t time);            // whether it disappears
	bool es_volume_is_check_time(EsVolume* volume, int32_t time);   // whether it is time to look at the volume again
	bool es_volume_set(EsVolume* volume, int32_t level);            // whether it is a change to show
	int32_t es_volume_opacity(const EsVolume* volume);
}

#endif   // ES_RUST_NOTIFICATIONS_H
