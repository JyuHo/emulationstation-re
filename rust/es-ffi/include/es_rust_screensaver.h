#pragma once
#ifndef ES_RUST_SCREENSAVER_H
#define ES_RUST_SCREENSAVER_H

// Part of es_rust.h: the screensaver logic (es-utils/src/screensaver). C++ keeps its components and
// gives the settings, the disk, the games, the fonts and the actions through EsSaverHost.

#include "es_rust_text.h"

extern "C"
{
	enum EsSaverLevel : uint8_t
	{
		ES_SAVER_ERROR = 0,
		ES_SAVER_DEBUG = 1
	};
	enum EsSaverState : uint8_t
	{
		ES_SAVER_INACTIVE = 0,
		ES_SAVER_FADE_OUT_WINDOW = 1,
		ES_SAVER_FADE_IN_VIDEO = 2,
		ES_SAVER_ACTIVE = 3
	};
	enum EsSaverMediaKind : uint8_t
	{
		ES_SAVER_MEDIA_NONE = 0,
		ES_SAVER_MEDIA_VIDEO = 1,
		ES_SAVER_MEDIA_IMAGE = 2
	};
	enum EsSaverRenderKind : uint8_t
	{
		ES_SAVER_RENDER_NONE = 0,
		ES_SAVER_RENDER_VIDEO = 1,
		ES_SAVER_RENDER_IMAGE = 2,
		ES_SAVER_RENDER_STATIC = 3
	};
	enum EsSaverLaunch : uint8_t
	{
		ES_SAVER_LAUNCH_NOTHING = 0,
		ES_SAVER_LAUNCH_GAME = 1,
		ES_SAVER_LAUNCH_GAME_LIST = 2
	};

	typedef void (*EsSaverAddPath)(void* out, EsText path);
	typedef void (*EsSaverAddGame)(void* out, uint64_t game);
	typedef void (*EsSaverAddSystem)(void* out, uint64_t system, bool isGameSystem, bool isCollection, bool hasImageViewer, bool hasIgnore);
	typedef void (*EsSaverAddDecoration)(void* out, EsText name, EsText path, EsText imageUrl);

	// What the screensaver asks to the rest of ES. The functions do not throw, and only use the
	// texts during the call.
	struct EsSaverHost
	{
		void* context;
		void (*settingString)(void* context, EsText name, void* out, EsAppend append);
		bool (*settingBool)(void* context, EsText name);
		int32_t (*settingInt)(void* context, EsText name);
		void (*systemConf)(void* context, EsText name, void* out, EsAppend append);
		int32_t (*random)(void* context, int32_t max);
		void (*log)(void* context, EsSaverLevel level, EsText text);
		int64_t (*now)(void* context);
		void (*formatTime)(void* context, int64_t timestamp, EsText format, void* out, EsAppend append);
		void (*language)(void* context, void* out, EsAppend append);
		bool (*exists)(void* context, EsText path);
		bool (*isDirectory)(void* context, EsText path);
		bool (*isRegularFile)(void* context, EsText path);
		void (*dirContent)(void* context, EsText dir, bool recursive, void* out, EsSaverAddPath add);
		void (*readText)(void* context, EsText path, void* out, EsAppend append);
		void (*screenshotPath)(void* context, void* out, EsAppend append);
		void (*menuFontPath)(void* context, void* out, EsAppend append);
		float (*letterHeight)(void* context, int32_t size, EsText fontPath);
		void (*systems)(void* context, void* out, EsSaverAddSystem add);
		void (*filesRecursive)(void* context, uint64_t system, void* out, EsSaverAddGame add);
		void (*gameVideoPath)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gameImagePath)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gameMarqueePath)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gamePath)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gameName)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gameSystemName)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gameSystemFullName)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gameSourceSystemName)(void* context, uint64_t game, void* out, EsAppend append);
		void (*gameSourceSystemFullName)(void* context, uint64_t game, void* out, EsAppend append);
		bool (*gameIsRemote)(void* context, uint64_t game);
		void (*decorationSets)(void* context, uint64_t game, void* out, EsSaverAddDecoration add);
		void (*fireEvent)(void* context, EsText name, EsTexts args);
		uint8_t (*viewing)(void* context);   // 0 other, 1 game list, 2 system select
		uint64_t (*gameListCursor)(void* context);   // 0 when there is none
		void (*selectedSystemName)(void* context, void* out, EsAppend append);
		bool (*suspendSupported)(void* context);
		void (*suspend)(void* context);
		int32_t (*powerMode)(void* context);
		void (*powerSaverRunning)(void* context, bool running);
		void (*audioDeinit)(void* context);
		void (*audioInit)(void* context);
		void (*audioChangePlaylist)(void* context);
		void (*audioPlayRandomMusic)(void* context);
	};

	struct EsSaverLabelPlan
	{
		bool present;
		float x;
		float y;
		float width;
		float height;
		int32_t fontSize;
		uint32_t color;
		uint32_t glowColor;
		uint32_t glowSize;
		bool useFontObject;
		uint8_t horizontal;
	};

	struct EsSaverGamePlan
	{
		int32_t viewportX;
		int32_t viewportY;
		int32_t viewportWidth;
		int32_t viewportHeight;
		EsSaverLabelPlan date;
		EsSaverLabelPlan time;
		EsSaverLabelPlan gameLabel;
		EsSaverLabelPlan systemLabel;
		bool hasDecoration;
		float decorationX;
		float decorationY;
		float decorationMaxWidth;
		float decorationMaxHeight;
		bool hasMarquee;
		float marqueeX;
		float marqueeY;
		float marqueeMaxWidth;
		float marqueeMaxHeight;
	};

	struct EsSaverScreen
	{
		int32_t width;
		int32_t height;
		float proportion;
		bool isVertical;
	};

	struct EsSaverMediaPlan
	{
		float x;
		float y;
		float width;
		float height;
		bool stretch;
	};

	struct EsSaverRender
	{
		uint8_t kind;
		bool drawVideo;
		uint8_t videoOpacity;
		bool drawFadingImage;
		bool drawImage;
		uint32_t imageRectColor;
		uint8_t imageOpacity;
		uint32_t staticColor;
	};

	struct EsSaverGameRender
	{
		int32_t viewportX;
		int32_t viewportY;
		int32_t viewportWidth;
		int32_t viewportHeight;
		bool showMarquee;
		uint8_t marqueeOpacity;
		bool showGameLabel;
		uint8_t gameLabelOpacity;
		bool showSystemLabel;
		uint8_t systemLabelOpacity;
		bool showDecoration;
		uint8_t decorationOpacity;
		bool showDate;
		uint8_t dateOpacity;
		bool showTime;
		uint8_t timeOpacity;
		bool debugRect;
		uint32_t debugColor;
	};

	struct EsSaverStart
	{
		bool cancelScreenSaver;
		bool fadingFromImage;
		uint8_t media;
	};

	struct EsSaverStop
	{
		bool fadingFromImage;
	};

	struct EsSaverUpdate
	{
		bool hasStart;
		bool clearFading;
		EsSaverStart start;
	};

	struct EsSaver;
	struct EsGameSaver;

	EsSaver* es_saver_new(void);
	void es_saver_free(EsSaver* state);
	void es_saver_reset_counts(EsSaver* state);
	uint64_t es_saver_count_game_list_nodes(EsSaver* state, const EsSaverHost* host, bool video);
	void es_saver_start(EsSaver* state, const EsSaverHost* host, EsSaverStart* out, void* pathOut, EsAppend append);
	void es_saver_stop(EsSaver* state, const EsSaverHost* host, EsSaverStop* out);
	void es_saver_next_video(EsSaver* state, const EsSaverHost* host, EsSaverStart* out, void* pathOut, EsAppend append);
	void es_saver_update(EsSaver* state, int32_t delta, const EsSaverHost* host, EsSaverUpdate* out, void* pathOut, EsAppend append);
	int32_t es_saver_next_update_timeout(EsSaver* state, const EsSaverHost* host);
	bool es_saver_allow_sleep(const EsSaver* state);
	bool es_saver_is_active(const EsSaver* state);
	void es_saver_render(const EsSaver* state, const EsSaverHost* host, bool imageHasImage, EsSaverRender* out);
	uint64_t es_saver_current_game(const EsSaver* state);
	uint8_t es_saver_launch_decision(const EsSaver* state, const EsSaverHost* host);
	void es_saver_pick_random_game_media(EsSaver* state, const EsSaverHost* host, bool video, void* out, EsAppend append);
	void es_saver_pick_random_custom_image(EsSaver* state, const EsSaverHost* host, bool video, void* out, EsAppend append);
	uint8_t es_saver_state(const EsSaver* state);
	float es_saver_opacity(const EsSaver* state);
	int32_t es_saver_timer(const EsSaver* state);
	int32_t es_saver_video_change_time(const EsSaver* state);
	bool es_saver_loading_next(const EsSaver* state);
	bool es_saver_has_video(const EsSaver* state);
	bool es_saver_has_image(const EsSaver* state);
	bool es_saver_has_fading_image(const EsSaver* state);
	uint64_t es_saver_media_count(const EsSaver* state, bool video);
	bool es_saver_media_loaded(const EsSaver* state, bool video);
	void es_saver_game_name(const EsSaver* state, void* out, EsAppend append);
	void es_saver_system_name(const EsSaver* state, void* out, EsAppend append);

	EsGameSaver* es_game_saver_new(const EsSaverHost* host, EsSaverScreen screen, EsSaverGamePlan* out);
	void es_game_saver_free(EsGameSaver* state);
	void es_game_saver_set_opacity(EsGameSaver* state, uint8_t opacity);
	uint8_t es_game_saver_opacity(const EsGameSaver* state);
	void es_game_saver_plan(const EsGameSaver* state, EsSaverGamePlan* out);
	void es_game_saver_set_game(EsGameSaver* state, const EsSaverHost* host, uint64_t game, EsSaverScreen screen, EsSaverGamePlan* out);
	bool es_game_saver_update(EsGameSaver* state, int32_t delta, const EsSaverHost* host, void* dateOut, EsAppend appendDate, void* timeOut, EsAppend appendTime);
	bool es_game_saver_video_update(EsGameSaver* state, int32_t delta, bool hasVideo, const EsSaverHost* host, void* dateOut, EsAppend appendDate, void* timeOut, EsAppend appendTime);
	void es_game_saver_image_set(EsGameSaver* state, const EsSaverHost* host, EsSaverMediaPlan* out);
	void es_game_saver_video_set(EsGameSaver* state, const EsSaverHost* host, EsSaverMediaPlan* out);
	float es_game_saver_video_fade(const EsGameSaver* state);
	int32_t es_game_saver_video_time(const EsGameSaver* state);
	void es_game_saver_render(const EsGameSaver* state, const EsSaverHost* host, EsSaverGameRender* out);
	void es_game_saver_video_render(const EsGameSaver* state, const EsSaverHost* host, EsSaverGameRender* out);
	void es_game_saver_font_path(const EsGameSaver* state, void* out, EsAppend append);
	void es_game_saver_decoration_path(const EsGameSaver* state, void* out, EsAppend append);
	void es_game_saver_marquee_path(const EsGameSaver* state, void* out, EsAppend append);
	void es_game_saver_game_text(const EsGameSaver* state, void* out, EsAppend append);
	void es_game_saver_system_text(const EsGameSaver* state, void* out, EsAppend append);
}

#endif   // ES_RUST_SCREENSAVER_H
