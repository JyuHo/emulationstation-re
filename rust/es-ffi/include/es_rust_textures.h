#pragma once
#ifndef ES_RUST_TEXTURES_H
#define ES_RUST_TEXTURES_H

// The part of es_rust.h for the pictures on the screen, see resources/TextureResource.h.

#include "es_rust.h"

extern "C"
{
	struct EsNewTexture
	{
		EsPixels size;
		bool isSmooth;
		bool isRepeated;
		bool hasSmallerCopies;
	};
	struct EsReadPicture
	{
		uint8_t* pixels;   // null: it cannot be read
		EsPixels size;
		EsPixels own;   // in the file
	};
	enum class EsTextureLevel : uint8_t
	{
		Error,
		Debug
	};
	// Gives the memory for a drawing, from the size in its file. Null: it is not to be drawn
	using EsChooseDrawing = uint8_t* (*)(void* context, EsArea own, EsPixels* size);

	// What the pictures ask. The first four functions are only called in the thread that draws, the others in any thread
	struct EsTextureFunctions
	{
		uint32_t (*create)(const EsNewTexture* texture, const uint8_t* pixels);   // 0: not enough memory
		void (*update)(uint32_t id, EsPixels size, const uint8_t* pixels);
		void (*bind)(uint32_t id);   // 0: no picture
		void (*destroy)(uint32_t id);

		void (*decode)(EsText file, int32_t index, EsPictureLimit limit, EsReadPicture* out);   // index: in a file that has several, or -1
		void (*free)(uint8_t* pixels);
		bool (*draw)(char* file, void* context, EsChooseDrawing choose);   // a SVG, that ends with a zero and can be changed
		bool (*readsDocuments)();
		void (*documentPage)(EsText document, int32_t page, int32_t dpi, void* out, EsAppend append);   // the path of a picture
		bool (*videoPicture)(EsText video, EsText to);

		EsPixels (*screen)();
		bool (*savesMemory)();
		bool (*readsLater)();   // the pictures of the themes are read by a thread
		size_t (*maxMemory)();   // in bytes
		void (*home)(void* out, EsAppend append);
		void (*cache)(void* out, EsAppend append);
		void (*resourcePath)(EsText path, void* out, EsAppend append);
		void (*log)(EsTextureLevel level, EsText line);
	};

	// All of them
	struct EsTextures;
	EsTextures* es_textures_open(const EsTextureFunctions* functions);
	// waits for the threads. The pictures can be closed after. Null does nothing
	void es_textures_close(EsTextures* textures);
	size_t es_textures_memory(const EsTextures* textures, uint8_t type);   // MemoryUsageType
	void es_textures_clean_up(const EsTextures* textures);   // to call at each frame
	void es_textures_clear_queue(const EsTextures* textures);
	size_t es_textures_queue_length(const EsTextures* textures);
	void es_textures_pause(const EsTextures* textures, bool isPaused);

	void es_textures_forget_closed(const EsTextures* textures);

	// One of them
	struct EsTexture;
	void es_textures_unload_all(const EsTextures* textures);   // the graphics card is for another program, or its context is made again
	void es_textures_reload_all(const EsTextures* textures);   // those that were loaded then
	void es_textures_keep_once(const EsTextures* textures, const EsTexture* texture);   // it stays there the next time
	struct EsTextureOptions
	{
		bool isRepeated;
		bool isSmooth;
		bool isKept;   // it stays in memory
		bool isReadLater;   // by a thread, when it is shown
	};
	// The one that another component shows, if there is one: limit is then also for it. Otherwise it is open, and with
	// isShared the next ones find it. group: components of different groups do not share it
	EsTexture* es_texture_share(const EsTextures* textures, EsText path, EsText group, EsTextureOptions options, const EsPictureLimit* limit, bool isShared);
	EsTexture* es_texture_open(const EsTextures* textures, EsText path, EsTextureOptions options, const EsPictureLimit* limit);   // no path: the pixels are given
	// null does nothing
	void es_texture_close(EsTexture* texture);
	void es_texture_ask(const EsTexture* texture);   // it is shown soon
	bool es_texture_bind(const EsTexture* texture);   // whether it is there
	bool es_texture_is_shared(const EsTexture* texture);   // whether another component shows it
	void es_texture_cancel(const EsTexture* texture);
	void es_texture_show_in(const EsTexture* texture, EsPictureLimit limit);   // also in this size
	void es_texture_grow(const EsTexture* texture, EsArea asked);
	void es_texture_replace(const EsTexture* texture, EsText file);   // with the content of a file
	void es_texture_show(const EsTexture* texture, const uint8_t* pixels, EsPixels size);   // those of a video, valid until the next ones
	bool es_texture_unload(const EsTexture* texture);   // whether it was loaded
	EsPixels es_texture_size(const EsTexture* texture);   // 0 until it is read
	EsArea es_texture_own_size(const EsTexture* texture);   // the size in the file
	bool es_texture_is_loaded(const EsTexture* texture);
	bool es_texture_is_repeated(const EsTexture* texture);
	bool es_texture_is_drawing(const EsTexture* texture);   // a SVG
	void es_texture_set_required(const EsTexture* texture, bool isRequired);   // it does not leave the memory
}

#endif // ES_RUST_TEXTURES_H
