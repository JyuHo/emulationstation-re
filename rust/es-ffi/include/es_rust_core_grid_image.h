#pragma once
#ifndef ES_RUST_CORE_GRID_IMAGE_H
#define ES_RUST_CORE_GRID_IMAGE_H

// Pure rules of the grid tiles, pictures, videos and animations of es-core
// (es-utils/src/core_grid_image.rs, carousel_component.rs, animation.rs and theme_shader.rs).

#include "es_rust_text.h"
#include "es_rust_video.h"

extern "C"
{
	// How the legacy picture of a tile takes its size
	enum EsTileLegacyPictureMode : uint8_t
	{
		ES_TILE_LEGACY_MIN,
		ES_TILE_LEGACY_RESIZE,
		ES_TILE_LEGACY_MAX
	};
	enum EsTileMarqueeAction : uint8_t
	{
		ES_TILE_MARQUEE_SET,
		ES_TILE_MARQUEE_REMOVE
	};

	struct EsTileLegacyPicture
	{
		float origin[2];
		float position[2];
		uint8_t mode;   // EsTileLegacyPictureMode
		float size[2];
	};
	struct EsTileForceMarquee
	{
		uint8_t action;   // EsTileMarqueeAction
		bool createPicture;
		bool isLinear;
		float position[2];
		float size[2];
		float defaultSize;
		float selectedSize;
	};

	// What findGameMedia asks of the components of a tile
	struct EsGameMediaHost
	{
		void* context;
		size_t (*childCount)(void* context, void* node);
		void* (*child)(void* context, void* node, size_t index);
		bool (*isVisible)(void* context, void* node);
		// Gives the value of the path binding and returns whether it has one
		bool (*pathBinding)(void* context, void* node, void* out, EsAppend append);
		bool (*imageHasImage)(void* context, void* node);
		bool (*videoHasPath)(void* context, void* node);
		void (*shownSize)(void* context, void* node, float out[2]);
	};

	// Only the String property type is kept as a shader parameter
	enum EsCorePropertyType : uint8_t
	{
		ES_CORE_PROPERTY_STRING = 0,
		ES_CORE_PROPERTY_INT = 1,
		ES_CORE_PROPERTY_FLOAT = 2,
		ES_CORE_PROPERTY_BOOL = 3,
		ES_CORE_PROPERTY_PAIR = 4,
		ES_CORE_PROPERTY_RECT = 5,
		ES_CORE_PROPERTY_UNKNOWN = 6
	};

	enum EsImagePathProperty : uint8_t
	{
		ES_IMAGE_PATH_PROPERTY_NONE,
		ES_IMAGE_PATH_PROPERTY_PATH,
		ES_IMAGE_PATH_PROPERTY_DEFAULT
	};

	enum EsImageThemePathAction : uint8_t
	{
		ES_IMAGE_THEME_NONE,
		ES_IMAGE_THEME_SET,
		ES_IMAGE_THEME_DEFAULT
	};
	struct EsImageThemePath
	{
		uint8_t action;   // EsImageThemePathAction
		bool clearPath;
	};

	enum EsImagePropertyGet : uint8_t
	{
		ES_IMAGE_GET_BASE,
		ES_IMAGE_GET_SIZE,
		ES_IMAGE_GET_PATH,
		ES_IMAGE_GET_DEFAULT,
		ES_IMAGE_GET_SHADER
	};
	enum EsImagePropertySet : uint8_t
	{
		ES_IMAGE_SET_BASE,
		ES_IMAGE_SET_ROUND_CORNERS,
		ES_IMAGE_SET_SHADER_ENABLED,
		ES_IMAGE_SET_SHADER_PARAMETER
	};
	struct EsImageSetPlan
	{
		uint8_t kind;   // EsImagePropertySet
		bool updateColors;
	};
	struct EsImageSizeProperty
	{
		bool applies;
		uint8_t first;   // index in sourceBounds: 2 for z, 3 for w
		uint8_t count;   // number of values from first
		float source[2];
		float target[2];
	};

	enum EsVideoThemePath : uint8_t
	{
		ES_VIDEO_THEME_KEEP,
		ES_VIDEO_THEME_USE_PATH,
		ES_VIDEO_THEME_USE_DEFAULT
	};
	enum EsVideoPropertyAction : uint8_t
	{
		ES_VIDEO_PROPERTY_BASE,
		ES_VIDEO_PROPERTY_PATH,
		ES_VIDEO_PROPERTY_ENABLED
	};
	struct EsVideoConfig
	{
		uint32_t startDelay;
		bool showSnapshotNoVideo;
		bool showSnapshotDelay;
		bool scaleSnapshot;
		uint8_t snapshotSource;   // ImageSource of ImageGridComponent.h
	};
	struct EsVideoPropertyPlan
	{
		bool forwardSnapshot;
		uint8_t action;   // EsVideoPropertyAction
	};
	enum EsVideoEnabledAction : uint8_t
	{
		ES_VIDEO_ENABLED_STOP,
		ES_VIDEO_ENABLED_THEMED
	};
	struct EsVideoSnapshotPaint
	{
		uint8_t opacity;
		bool updatesScale;
		float scale;
	};

	enum EsVideoVlcGet : uint8_t
	{
		ES_VIDEO_VLC_GET_BASE,
		ES_VIDEO_VLC_GET_SHADER,
		ES_VIDEO_VLC_GET_SIZE
	};
	enum EsVideoVlcSet : uint8_t
	{
		ES_VIDEO_VLC_SET_BASE,
		ES_VIDEO_VLC_SET_SIZE_PAIR,
		ES_VIDEO_VLC_SET_ROUND_CORNERS,
		ES_VIDEO_VLC_SET_SHADER_PARAMETER
	};

	struct EsCarouselTemplateMenu
	{
		uint32_t textColor;
		uint32_t textSelectedColor;
		EsText textFontPath;
		int32_t textFontSize;
		uint32_t textSmallColor;
		EsText textSmallFontPath;
		int32_t textSmallFontSize;
		uint32_t textSmallSelectedColor;
		int32_t screen[2];
	};

	struct EsAnimationDelay
	{
		int32_t time;
		bool isWaiting;
	};
	struct EsAnimationProgress
	{
		float value;
		bool isFinished;
	};

	// Tiles of a grid
	EsTileLegacyPicture es_tile_legacy_picture(const float place[2], const float size[2], uint8_t fit, bool isDefault);
	float es_tile_label_font_size(float fontSize, int32_t screenWidth, int32_t screenHeight);
	EsTileForceMarquee es_tile_force_marquee(bool hasStandardMarquee, bool pathEmpty, bool hasPicture);
	// Returns the largest media of the children of root, or null
	void* es_tile_find_game_media(void* root, const EsGameMediaHost* host);
	bool es_tile_favorite_binding(EsText value);
	void es_tile_force_size(const float size[2], float selectedZoom, float out[2]);
	void es_tile_theme_padding(const float padding[4], const float screen[2], float out[4]);
	bool es_tile_selection_around_picture(EsText mode);
	void es_tile_theme_background_colors(uint32_t currentCenter, uint32_t currentEdge, bool hasColor, uint32_t color, bool hasCenter, uint32_t center,
	    bool hasEdge, uint32_t edge, uint32_t out[2]);
	void es_tile_theme_picture_colors(uint32_t currentColor, uint32_t currentColorEnd, bool hasColor, uint32_t color, bool hasColorEnd, uint32_t colorEnd,
	    uint32_t out[2]);
	int8_t es_tile_picture_size_mode(bool hasSize, bool hasMinSize, bool hasMaxSize);   // EsTileFit, or -1
	bool es_tile_nine_patch_visible(bool hasVisible, bool visible);

	// Pictures and shaders
	bool es_core_shader_parameter_name(EsText name, void* out, EsAppend append);
	float es_core_shader_parameter_float(bool hasValue, EsText value);
	void es_core_shader_parameter_text(double value, void* out, EsAppend append);
	bool es_core_shader_enabled(double value);
	// Gives the previous value and returns true when it replaces the empty current one
	bool es_core_shader_merge_parameter(EsText previousPath, EsText currentPath, EsText currentValue, bool hasPrevious, EsText previousValue, void* out,
	    EsAppend append);
	void es_core_property_scale(bool hasParent, const float parent[2], const float screen[2], float out[2]);
	void es_core_property_relative_size(const float size[2], const float scale[2], float out[2]);
	uint8_t es_core_image_path_property(EsText name, bool isString);   // EsImagePathProperty
	uint8_t es_core_image_property_get(EsText name);                   // EsImagePropertyGet
	EsImageSetPlan es_core_image_property_set(EsText name, uint8_t valueType);
	EsImageSizeProperty es_core_image_size_property(EsText name, uint8_t valueType, double floatValue, const float pair[2], const float scale[2],
	    const float currentTarget[2]);
	// Gives the binding name and returns whether the property is a string ending with _binding
	bool es_core_image_shader_binding(EsText name, bool isString, void* out, EsAppend append);
	EsImageThemePath es_core_image_theme_path(bool hasPath, EsText path, bool hasPlaylist, bool defaultNonempty);
	// asks exists only when the new path is a new non-empty path
	bool es_core_image_default_path_shown(EsText oldDefault, EsText newPath, bool pathEmpty, void* context,
	    bool (*exists)(void* context, EsText path));

	// Videos
	EsVideoConfig es_core_video_default_config();
	bool es_core_video_starts_top_window(uint32_t guiStackSize);
	uint8_t es_core_video_theme_path(bool hasPath, EsText path, bool defaultNonempty, void* context, bool (*exists)(void* context, EsText path));
	EsVideoPropertyPlan es_core_video_property_plan(bool hasStoryBoard, bool snapshotStoryBoard, uint8_t valueType, EsText name);
	void es_core_video_property_path(EsText path, bool exists, EsText defaultPath, void* out, EsAppend append);
	uint8_t es_core_video_set_enabled(EsPlayback* playback, bool enabled);   // EsVideoEnabledAction
	bool es_core_video_snapshot_draws(float t);
	EsVideoSnapshotPaint es_core_video_snapshot_paint(float t, uint8_t ownOpacity, bool hasScaleProperty, float componentScale, bool isPlaying,
	    bool scaleSnapshot);
	uint8_t es_core_video_vlc_property_get(EsText name);                 // EsVideoVlcGet
	uint8_t es_core_video_vlc_property_set(EsText name, uint8_t type);   // EsVideoVlcSet

	// Carousel templates
	void es_carousel_component_template_xml(EsText xml, void* out, EsAppend append);
	void es_carousel_component_template_menu(const EsCarouselTemplateMenu* menu, void* out, void (*add)(void* out, EsText key, EsText value));

	// Animations
	EsAnimationDelay es_animation_controller_delay(int32_t time, int32_t deltaTime);
	EsAnimationProgress es_animation_controller_progress(int32_t time, int32_t duration, bool reverse);
}

#endif   // ES_RUST_CORE_GRID_IMAGE_H
