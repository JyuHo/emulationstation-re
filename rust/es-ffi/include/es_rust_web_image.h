#pragma once
#ifndef ES_RUST_WEB_IMAGE_H
#define ES_RUST_WEB_IMAGE_H

// Part of es_rust.h: pictures read from the web (es-utils/src/web_image.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsWebImage;
	typedef bool (*EsWebImageExists)(void* context, EsText path);
	typedef int64_t (*EsWebImageChanged)(void* context, EsText path);
	typedef void (*EsWebImageRemove)(void* context, EsText path);
	struct EsWebImageFiles
	{
		void* context;
		EsWebImageExists exists;
		EsWebImageChanged changed;
		EsWebImageRemove remove;
	};
	enum EsWebImageChoice : uint8_t
	{
		ES_WEB_IMAGE_NOT_REMOTE,
		ES_WEB_IMAGE_IGNORE,
		ES_WEB_IMAGE_LOCAL,
		ES_WEB_IMAGE_QUEUED
	};
	EsWebImage* es_web_image_new(double keepInCacheDuration);
	void es_web_image_free(EsWebImage* image);
	EsWebImageChoice es_web_image_set_image(EsWebImage* image, EsText address, EsText cachePath, int64_t now, const EsWebImageFiles* files);
	void es_web_image_local_file(const EsWebImage* image, void* out, EsAppend append);
	bool es_web_image_has_pending(const EsWebImage* image);
	void es_web_image_url_to_load(const EsWebImage* image, void* out, EsAppend append);
	void es_web_image_take_url_to_load(EsWebImage* image, void* out, EsAppend append);
	bool es_web_image_wait_loaded(const EsWebImage* image);
	void es_web_image_set_wait_loaded(EsWebImage* image, bool waitLoaded);
	bool es_web_image_request_ready(const EsWebImage* image, bool success, const EsWebImageFiles* files);
	void es_web_image_cleanup(const EsWebImage* image, EsText cachePath, const EsWebImageFiles* files);
	struct EsWebImageClipArea
	{
		float x;
		float y;
		float width;
		float height;
	};
	EsWebImageClipArea es_web_image_clip_area(float x, float y, float width, float height);
}

#endif   // ES_RUST_WEB_IMAGE_H
