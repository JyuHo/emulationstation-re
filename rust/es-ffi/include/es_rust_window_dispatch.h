#pragma once
#ifndef ES_RUST_WINDOW_DISPATCH_H
#define ES_RUST_WINDOW_DISPATCH_H

// The decisions of the window split from its C++ files (es-utils/src/window_dispatch.rs): input routing,
// render and update plans, the splash screen, screenshots and the early help prompts.

#include "es_rust_main_window.h"
#include "es_rust_text.h"
#include "es_rust_window.h"

extern "C"
{
	// WindowInput.cpp
	typedef int32_t (*EsFirstPlayerDevice)(void* context);   // -1 when the first player has no pad
	bool es_window_input_filtered(int32_t deviceIndex, bool firstJoystickOnly, void* context, EsFirstPlayerDevice firstPlayer);

	enum EsScreenSaverInput : uint8_t
	{
		ES_SAVER_INPUT_NONE,
		ES_SAVER_INPUT_CONSUMED,   // the right or select button was released: idle time reset
		ES_SAVER_INPUT_NEXT_VIDEO,
		ES_SAVER_INPUT_LAUNCH
	};
	typedef bool (*EsHasCurrentGame)(void* context);
	EsScreenSaverInput es_window_screen_saver_input(EsRest* rest, bool hasScreenSaver, bool isActive, bool controlsEnabled, EsText behavior,
	    bool mappedRightLike, bool mappedSelect, bool mappedStart, bool valueNonzero, void* context, EsHasCurrentGame hasCurrentGame);
	void es_window_input_force_sleep(EsRest* rest);

	// WindowScreensaver.cpp
	struct EsCancelScreenSaver
	{
		bool stop;       // the screensaver was drawn and must be stopped
		bool wakes;      // the rest state was sleeping, fire the wake event
		bool consumed;   // stop or wakes
	};
	EsCancelScreenSaver es_window_cancel_screensaver(EsRest* rest, bool hasScreenSaver, bool isRendered);

	// What remains of an input after the screensaver controls
	struct EsInputRoute
	{
		bool controllerActivity;
		bool gui;
	};
	EsInputRoute es_window_input_route(bool isShortcut, bool hasControllerActivity, bool hasGui);

	// WindowRender.cpp
	EsPage es_window_page(bool isMsgBox, bool isPopupTag, bool isLoadingTag);
	struct EsRenderPlan
	{
		bool hasSurroundings;
		bool help;
		bool statistics;
		bool clock;
		bool controllerActivity;
		bool battery;
	};
	EsRenderPlan es_window_render_plan(size_t stackSize, bool fullScreenMenus, bool isSmallScreen, bool drawFramerate, bool hasFrameDataText,
	    bool drawClock, bool hasClock, bool showControllerActivity, bool hasControllerActivity, bool renderedHelpPrompts, bool hasBatteryIndicator);

	struct EsRenderOverlayPlan
	{
		bool notifications;       // popups and async notifications
		bool renderScreenSaver;   // always, it can fade out
		bool screenExtras;
		bool volume;
		bool calibration;
		bool gunAims;
	};
	EsRenderOverlayPlan es_window_render_overlay_plan(bool renderScreenSaver, bool hasVolumeInfo, bool volumePopup, bool hasCalibrationText,
	    bool hasGuns, bool drawGunCrosshair);
	typedef bool (*EsAllowSleep)(void* context);
	bool es_window_render_sleep(EsRest* rest, uint32_t screensaverTime, bool hasScreenSaver, void* context, EsAllowSleep allowSleep);
	bool es_window_blur_enabled(bool menuBackdropBlur);

	// WindowSplash.cpp
	bool es_window_take_screenshot_request(bool* requested);
	void es_window_screenshot_name(EsDate date, void* out, EsAppend append);
	void es_window_screenshot_path(EsText folder, EsDate date, void* out, EsAppend append);
	void es_window_screenshot_message(bool isSaved, EsText name, EsText savedLabel, EsText failedLabel, void* out, EsAppend append);

	enum EsEarlyHelpAction : uint8_t
	{
		ES_EARLY_HELP_NOTHING,
		ES_EARLY_HELP_WITH_OPACITY,
		ES_EARLY_HELP_NORMAL
	};
	struct EsEarlyHelpPlan
	{
		EsEarlyHelpAction action;
		bool renderedPrompts;
	};
	EsEarlyHelpPlan es_window_early_help(uint8_t opacity);

	typedef bool (*EsWindowPathExists)(void* context, EsText path);
	bool es_window_use_alternate_splash(EsText alternate, void* context, EsWindowPathExists exists);

	enum EsCustomSplash : uint8_t
	{
		ES_CUSTOM_SPLASH_HIDDEN,
		ES_CUSTOM_SPLASH_USE_IMAGE,   // the imagePath given to setCustomSplashScreen
		ES_CUSTOM_SPLASH_USE_CUSTOM   // getCustomSplashScreenImage()
	};
	EsCustomSplash es_window_custom_splash(bool hideWindow, EsText imagePath, void* context, EsWindowPathExists exists);

	bool es_window_splash_create(bool hasSplash);
	bool es_window_splash_render(bool hasSplash);
	bool es_window_splash_close(bool hasSplash);

	// WindowUpdate.cpp
	bool es_window_update_statistics(EsFrames* frames, int32_t deltaTime, bool drawFramerate, EsFrames* counted);
	bool es_window_update_clock(EsRest* rest, int32_t deltaTime, bool drawClock, bool hasClock);
	bool es_window_clock_year_is_set(int32_t year);   // tm_year
	EsText es_window_clock_format(bool clockMode12);

	// WindowInit.cpp and WindowTheme.cpp
	uint32_t es_window_clock_color();
	struct EsWindowClockPlacement
	{
		float x;
		float y;
		float width;
		float height;
	};
	EsWindowClockPlacement es_window_clock_placement(int32_t screenWidth, int32_t screenHeight, float fontHeight);
	struct EsWindowClockFallback
	{
		bool useColor;   // the help text color applies to the clock
		bool useFont;    // the help font applies to the clock
	};
	EsWindowClockFallback es_window_clock_fallback(bool hasClockElement, bool hasHelpElement, bool hasTextColor, bool hasFontPath,
	    bool hasFontSize);
	typedef float (*EsWindowZIndex)(const void* extra);
	// Sorts the extras by z-index, the smallest first, equal ones in their order
	void es_window_sort_extras(void** extras, size_t count, EsWindowZIndex zIndex);
}

#endif   // ES_RUST_WINDOW_DISPATCH_H
