#pragma once
#ifndef ES_RUST_SPLASH_H
#define ES_RUST_SPLASH_H

// The pure rules of the splash screen (es-utils/src/splash.rs), see es-core/src/Splash.h.
// The components, the theme, the resources and the drawing stay in C++.

#include "es_rust_text.h"

extern "C"
{
	// The values of a new splash, before the theme changes them
	struct EsSplashDefaults
	{
		uint32_t backgroundColor;
		float roundCorners;
		float percent;
	};
	EsSplashDefaults es_splash_defaults(void);

	// The splash theme of the resources of ES, and the one in the folder of a theme set
	void es_splash_theme_resource_name(bool fullScreen, void* out, EsAppend append);
	void es_splash_theme_set_file(bool fullScreen, EsText path, void* out, EsAppend append);

	// Which theme file is used, whether it is loaded, and whether the old layout stays
	struct EsSplashThemeChoice
	{
		bool useThemeSetFile;
		bool loadTheme;
		bool oldLayout;
	};
	EsSplashThemeChoice es_splash_theme_choice(bool themeSetFound, bool themeSetFileExists, bool defaultFileExists, bool oldByDefault);

	// If the path of the background of the theme replaces the image of the splash
	bool es_splash_theme_background_path(bool hasPath, EsText path, bool fileExists);

	// Where the background goes, and how it is sized and rounded
	struct EsSplashLayout
	{
		float originX;
		float originY;
		float positionX;
		float positionY;
		bool hasMaxSize;
		float maxWidth;
		float maxHeight;
		bool hasMinSize;
		float minWidth;
		float minHeight;
		bool hasRoundCorners;
		float roundCorners;
		bool linearSmooth;
		bool applyTheme;
	};
	EsSplashLayout es_splash_layout(bool fullScreen, bool oldLayout, bool hasThemeBackground, bool hasLinearSmooth, bool linearSmooth, int32_t screenWidth, int32_t screenHeight);

	// The label of the splash, and what it has from the theme or from its defaults
	struct EsSplashLabel
	{
		uint32_t color;
		float positionX;
		float positionY;
		float width;
		bool applyTheme;
		bool applyGlow;
		uint32_t glowColor;
		uint32_t glowSize;
		float glowOffsetX;
		float glowOffsetY;
	};
	EsSplashLabel es_splash_label(bool oldLayout, bool fullScreen, bool hasThemeLabel, int32_t screenWidth, int32_t screenHeight);

	// The default progress bar, before the theme changes it
	struct EsSplashProgress
	{
		float width;
		float height;
		float x;
		float y;
		uint32_t inactiveShift;
		uint32_t inactiveShiftEnd;
		bool inactiveGradientHorizontal;
		uint32_t activeShift;
		uint32_t activeShiftEnd;
		bool activeGradientHorizontal;
		float barRoundCorners;
		bool applyTheme;
		bool applyActiveTheme;
	};
	EsSplashProgress es_splash_progress(int32_t screenWidth, int32_t screenHeight, bool oldLayout, bool hasThemeProgressbar, bool hasThemeActive);
	float es_splash_progress_round_corners(bool hasThemeProgressbar, float themeRoundCorners);

	// The background colour of the whole screen
	uint32_t es_splash_background_color(bool hasColor, uint32_t color);

	// What one frame of the splash does
	struct EsSplashRender
	{
		bool skip;
		uint8_t alpha;
		uint32_t background;
		bool showProgress;
		float progressWidth;
		float progressHeight;
		float radius;
		bool stencil;
		bool drawText;
		bool swap;
	};
	EsSplashRender es_splash_render(float opacity, uint32_t backgroundColor, float percent, float roundCorners, float progressWidth, float progressHeight, bool hasText, bool swapBuffers);

	// Where an extra is drawn: below the background, over it, over the text, or never when its z-index is not a number
	enum EsSplashBucket : uint8_t
	{
		ES_SPLASH_BUCKET_BELOW_FIVE,
		ES_SPLASH_BUCKET_FIVE_TO_TEN,
		ES_SPLASH_BUCKET_TEN_AND_MORE,
		ES_SPLASH_BUCKET_NEVER,
	};
	EsSplashBucket es_splash_extra_bucket(float zIndex);

	// The order of the extras: the smallest z-index first, ties keep their order
	void es_splash_sort_extras(const float* zIndex, size_t count, size_t* order);

	// Whether the game splash applies the bindings, and the resources it keeps for the next launch
	bool es_splash_bindings(bool hasBindable, bool fullScreen);
	bool es_splash_keeps_resources(bool fullScreen);
	enum EsSplashKeep : uint8_t
	{
		ES_SPLASH_KEEP_NONE = 0,
		ES_SPLASH_KEEP_FONT = 1,
		ES_SPLASH_KEEP_IMAGE = 2,
		ES_SPLASH_KEEP_NINEPATCH = 4,
	};
	uint8_t es_splash_keep_kind(bool isText, bool isImage, bool isNinePatch);
}

#endif   // ES_RUST_SPLASH_H
