#pragma once
#ifndef ES_RUST_CORE_SOCLE_H
#define ES_RUST_CORE_SOCLE_H

// Part of es_rust.h: the base of es-core moved to Rust (es-utils/src/core_*.rs):
// the log, the watchers, the resources, the renderer and ImageIO. C++ keeps the files, the threads,
// the signals, SDL, OpenGL, FreeType, HarfBuzz, FriBidi, stb and SDL_image.

#include "es_rust_text.h"

extern "C"
{
	// ---------------------------------------------------------------------------------------------
	// Log (core_log.rs)

	struct EsCoreLogDateTime
	{
		int32_t year;
		int32_t month;
		int32_t day;
		int32_t hour;
		int32_t minute;
		int32_t second;
	};

	// The LogLevel of C++ (LogError .. LogDebug), or -1 when the log is disabled
	int32_t es_core_log_level(bool debug, EsText setting);
	void es_core_log_prefix(EsCoreLogDateTime time, uint64_t threadId, int32_t level, void* out, EsAppend append);
	void es_core_log_elapsed(EsText message, int32_t elapsedMs, void* out, EsAppend append);

	struct EsCoreLogRotation;
	EsCoreLogRotation* es_core_log_rotation_new(EsText folder, size_t maxArchives);
	void es_core_log_rotation_free(EsCoreLogRotation* plan);
	void es_core_log_rotation_log_path(const EsCoreLogRotation* plan, void* out, EsAppend append);
	void es_core_log_rotation_remove_path(const EsCoreLogRotation* plan, void* out, EsAppend append);
	size_t es_core_log_rotation_rename_count(const EsCoreLogRotation* plan);
	bool es_core_log_rotation_rename(const EsCoreLogRotation* plan, size_t index, void* fromOut, EsAppend appendFrom, void* toOut, EsAppend appendTo);

	// The queue and the flags of the background writer; C++ owns the mutex, the condition variable, the thread and the file
	struct EsCoreLogState;
	EsCoreLogState* es_core_log_state_new();
	void es_core_log_state_free(EsCoreLogState* state);
	void es_core_log_state_open(EsCoreLogState* state, int32_t level, bool debugToStderr);
	bool es_core_log_state_disable(EsCoreLogState* state);
	bool es_core_log_state_is_enabled(const EsCoreLogState* state);
	void es_core_log_state_set_level(EsCoreLogState* state, int32_t level);
	int32_t es_core_log_state_level(const EsCoreLogState* state);
	void es_core_log_state_enqueue(EsCoreLogState* state, int32_t level, const uint8_t* data, size_t length);
	void es_core_log_state_set_shutdown(EsCoreLogState* state, bool value);
	bool es_core_log_state_is_shutdown(const EsCoreLogState* state);
	bool es_core_log_state_needs_work(const EsCoreLogState* state);
	void es_core_log_state_set_emergency(EsCoreLogState* state, bool value);
	bool es_core_log_state_emergency(const EsCoreLogState* state);
	bool es_core_log_state_take_emergency(EsCoreLogState* state);
	bool es_core_log_state_count_batch(EsCoreLogState* state);   // true: flush the file

	struct EsCoreLogBatch;
	EsCoreLogBatch* es_core_log_state_take_batch(EsCoreLogState* state);
	size_t es_core_log_batch_count(const EsCoreLogBatch* batch);
	// null if out of range. The returned text stays valid as long as the batch lives
	const uint8_t* es_core_log_batch_line(const EsCoreLogBatch* batch, size_t index, size_t* length, bool* toStderr);
	void es_core_log_batch_free(EsCoreLogBatch* batch);

	// ---------------------------------------------------------------------------------------------
	// Watchers (core_watchers.rs)

	struct EsCoreBatteryInfo
	{
		bool hasBattery;
		int32_t level;
		bool isCharging;
	};
	bool es_core_battery_changed(const EsCoreBatteryInfo* previous, const EsCoreBatteryInfo* next);

	struct EsCoreNetworkWatcher;
	EsCoreNetworkWatcher* es_core_network_watcher_new(bool planeModeSupported);
	void es_core_network_watcher_free(EsCoreNetworkWatcher* watcher);
	struct EsCoreNetworkState
	{
		bool isConnected;
		bool isPlaneMode;
	};
	bool es_core_network_watcher_update(EsCoreNetworkWatcher* watcher, EsText ip, bool planeModeEnabled, EsCoreNetworkState* state);

	struct EsCoreWatchers;
	struct EsCoreWatchersHost
	{
		void* context;
		bool (*isRunning)(void* context);
		bool (*enabled)(void* context, void* component);
		int32_t (*updateTime)(void* context, void* component);
		bool (*check)(void* context, void* component);
		void (*changed)(void* context, void* component);
	};
	EsCoreWatchers* es_core_watchers_new();
	void es_core_watchers_free(EsCoreWatchers* watchers);
	void es_core_watchers_register(EsCoreWatchers* watchers, void* component, int64_t nowNs, int32_t initialMs);
	void es_core_watchers_reset(EsCoreWatchers* watchers, void* component, int64_t nowNs);
	size_t es_core_watchers_component_count(const EsCoreWatchers* watchers);
	void* es_core_watchers_component_at(const EsCoreWatchers* watchers, size_t index);
	void es_core_watchers_clear_components(EsCoreWatchers* watchers);
	void es_core_watchers_add_notification(EsCoreWatchers* watchers, void* listener);
	void es_core_watchers_remove_notification(EsCoreWatchers* watchers, void* listener);
	size_t es_core_watchers_notification_count(const EsCoreWatchers* watchers);
	void* es_core_watchers_notification_at(const EsCoreWatchers* watchers, size_t index);
	void es_core_watchers_set_running(EsCoreWatchers* watchers, bool value);
	bool es_core_watchers_is_running(const EsCoreWatchers* watchers);
	void es_core_watchers_set_paused(EsCoreWatchers* watchers, bool value);
	bool es_core_watchers_is_paused(const EsCoreWatchers* watchers);
	void es_core_watchers_run_round(EsCoreWatchers* watchers, const EsCoreWatchersHost* host, int64_t nowNs);

	// ---------------------------------------------------------------------------------------------
	// Resources (core_resources.rs)

	struct EsCoreFontChoice
	{
		int32_t size;
		int32_t drawn;
	};
	void es_core_font_choice(int32_t requested, float scale, EsText path, EsText defaultPath, EsCoreFontChoice* out, void* outPath, EsAppend appendPath);

	bool es_core_theme_font(bool hasOriginal, int32_t originalSize, EsText originalPath, uint32_t properties, bool hasFontSize, float fontSize,
	    bool hasFontPath, EsText fontPath, EsText defaultPath, int32_t screenWidth, int32_t screenHeight, int32_t* outSize, void* outPath, EsAppend appendPath);

	struct EsCoreTextureOptions
	{
		bool isKept;
		bool isReadLater;
	};
	EsCoreTextureOptions es_core_texture_options(bool dynamic, EsText path, bool forceLoad, bool asyncImages);

	// ---------------------------------------------------------------------------------------------
	// Renderers (core_renderers.rs)

	float es_core_screen_proportion(int32_t width, int32_t height);
	bool es_core_screen_is_vertical(int32_t width, int32_t height);
	bool es_core_screen_is_small(EsText forceSetting, int32_t width, int32_t height);
	bool es_core_screen_fullscreen_menus(EsText fullSetting, EsText forceSetting, int32_t width, int32_t height);
	struct EsCoreScreenResize
	{
		int32_t window_width;
		int32_t window_height;
		int32_t width;
		int32_t height;
		int32_t offset_x;
		int32_t offset_y;
	};
	bool es_core_screen_resize(int32_t currentWindowWidth, int32_t currentWindowHeight, int32_t width, int32_t height,
	    int32_t userWidth, int32_t userHeight, int32_t offsetX, int32_t offsetY, int32_t turns, EsCoreScreenResize* out);
	bool es_core_screen_margin_changed(int32_t oldX, int32_t oldY, int32_t newX, int32_t newY);

	enum class EsCoreWindowMode : uint8_t
	{
		Windowed,
		FullscreenBorderless,
		Fullscreen,
	};
	EsCoreWindowMode es_core_window_mode(bool isWindowed, bool borderless);
	bool es_core_window_maximized_size(bool isMaximized, int32_t* width, int32_t* height);
	bool es_core_window_should_center(bool isWindowed, bool positionUndefined);
	bool es_core_window_apply_real_size(bool isWindowed, bool pixelsOk, int32_t pixelWidth, int32_t pixelHeight, int32_t windowWidth, int32_t windowHeight);
	bool es_core_window_restore_position(bool isWindowed, int32_t windowWidth, int32_t windowHeight);
	bool es_core_window_reset_position(bool isWindowed, bool hasDisplayMode, int32_t windowWidth, int32_t windowHeight, int32_t modeWidth, int32_t modeHeight);

	struct EsCoreGlVersion
	{
		int32_t major;
		int32_t minor;
	};
	EsCoreGlVersion es_core_gl_first_version(bool isEs);
	bool es_core_gl_next_version(bool isEs, EsCoreGlVersion previous, EsCoreGlVersion* next);
	bool es_core_gl_version_supported(bool isEs, int32_t major, int32_t minor, bool profileOk);
	void es_core_gl_driver_name(bool isEs, void* out, EsAppend append);
	void es_core_gl_downgrade_message(EsCoreGlVersion previous, EsCoreGlVersion next, EsText error, void* out, EsAppend append);
	void es_core_gl_mismatch_message(bool isEs, int32_t major, int32_t minor, void* out, EsAppend append);
	bool es_core_vsync_attempt(bool vsync, uint32_t attempt, int32_t* interval);
	bool es_core_renderer_uses_shader(size_t vertexCount, bool hasShader, EsText path);

	void es_core_frame_invalidate();
	bool es_core_frame_take_changed();

	// ---------------------------------------------------------------------------------------------
	// ImageIO (core_image.rs)

	void es_core_image_downscale_box(const uint8_t* src, size_t srcPitch, size_t srcWidth, size_t srcHeight,
	    uint8_t* dst, size_t dstWidth, size_t dstHeight);
	bool es_core_image_can_resize_stb(size_t srcWidth, size_t srcHeight, size_t srcPitch, size_t dstWidth, size_t dstHeight);
	bool es_core_image_png_size_ok(size_t size);
	bool es_core_image_png_source_ok(int32_t width, int32_t height);
	struct EsCorePngPlan
	{
		int32_t width;
		int32_t height;
		bool resized;
	};
	bool es_core_image_png_plan(int32_t sourceWidth, int32_t sourceHeight, bool hasLimit, float limitWidth, float limitHeight, bool limitCovers,
	    int32_t screenWidth, int32_t screenHeight, EsCorePngPlan* out);
	enum class EsCoreAnimationStep : uint8_t
	{
		NotRequested,
		UseFrame,
		RetrySingle,
		MissingFrame,
	};
	EsCoreAnimationStep es_core_image_animation_step(int32_t subIndex, bool animationLoaded, int32_t frameCount);
	bool es_core_image_try_png_fast_path(int32_t subIndex);
	struct EsCoreMultiBitmapPlan
	{
		int32_t totalFrames;
		int32_t frameTime;
		bool hasAnimation;
	};
	void es_core_image_multi_bitmap_plan(int32_t frameCount, int32_t firstDelay, EsCoreMultiBitmapPlan* out);
}

#endif   // ES_RUST_CORE_SOCLE_H
