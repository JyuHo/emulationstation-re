#pragma once
#ifndef ES_RUST_NOTIFICATION_WIDGETS_H
#define ES_RUST_NOTIFICATION_WIDGETS_H

// Part of es_rust.h: the boxes of the notifications (es-utils/src/async_notification_widget.rs,
// volume_info_widget.rs).

#include "es_rust_widget.h"

extern "C"
{
	struct EsFont;

	// The box of a download or a scrape
	struct EsAsyncNotificationLook
	{
		EsText backgroundPath;
		uint32_t edgeColor;
		uint32_t centerColor;
		float corner[2];
		uint32_t titleColor;
		uint32_t textColor;
	};
	void es_async_notification_init(EsComponent* component, const EsTextures* textures, const EsFont* font, const EsAsyncNotificationLook* look, bool hasAction, float size[2]);
	void es_async_notification_set_texts(EsComponent* component, EsText title, EsText text, EsText action);
	void es_async_notification_set_percent(EsComponent* component, int32_t percent);

	// The box of the volume
	struct EsVolumeInfoLook
	{
		EsText backgroundPath;
		uint32_t edgeColor;
		uint32_t centerColor;
		float corner[2];
		uint32_t textColor;
		uint32_t smallColor;
		bool isSmallScreen;
	};
	void es_volume_info_init(EsComponent* component, const EsTextures* textures, const EsFont* font, const EsVolumeInfoLook* look, float size[2]);
	void es_volume_info_set_level(EsComponent* component, int32_t level);
}

#endif   // ES_RUST_NOTIFICATION_WIDGETS_H
