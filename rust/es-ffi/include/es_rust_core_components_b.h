#pragma once
#ifndef ES_RUST_CORE_COMPONENTS_B_H
#define ES_RUST_CORE_COMPONENTS_B_H

// Part of es_rust.h: the pure rules of the components of es-core (es-utils/src/core_components_b.rs).

#include "es_rust_text.h"

struct EsComponent;
struct EsFont;
struct EsTexture;

typedef bool (*EsPathExists)(void* context, EsText path);

extern "C"
{
	// Carousel theme (CarouselTheme.cpp, CarouselLogos.cpp, CarouselInput.cpp, CarouselCursor.cpp)
	uint8_t es_carousel_kind(EsText type);
	uint8_t es_carousel_alignment(EsText alignment);
	uint8_t es_carousel_image_source(EsText source);
	bool es_carousel_gradient_horizontal(EsText gradientType);
	void es_carousel_theme_size(EsText view, const float size[2], const float screen[2], float out[2]);
	int32_t es_carousel_shown(float maxLogoCount);
	uint8_t es_carousel_side(bool vertical, uint8_t alignment);   // EsCarouselSide
	EsText es_carousel_media_name(uint8_t source);               // CarouselImageSource
	bool es_carousel_logo_as_image(uint8_t source, bool hasPath, bool pathExists);
	bool es_carousel_logo_rotates_by_target(uint8_t source, const float size[2], const float logo[2]);
	void es_carousel_logo_origin(bool vertical, uint8_t alignment, float out[2]);
	void es_carousel_logo_position(const float logo[2], const float origin[2], float out[2]);
	bool es_carousel_logo_updated(int32_t index, int32_t count, int32_t start, int32_t visible, int32_t cursor);
	bool es_carousel_slides(bool moveCarousel, bool instantPowerSaver);
	int32_t es_carousel_transition_duration(bool slides, bool instantTransition, float speed);

	// Tiles of a grid (GridTileComponent.cpp, GridTileState.cpp, GridTileTheme*.cpp, GridTileRender.cpp, GridTileResize.cpp, GridTileSelect.cpp)
	uint8_t es_tile_fit_from_theme(EsText sizeMode);   // EsTileFit of es_rust_tile.h
	void es_tile_default_size(const float screen[2], float out[2]);
	bool es_tile_is_default_picture(bool isDefault, EsText path);
	bool es_tile_padding_scales(const float padding[4]);
	bool es_tile_label_visible(bool visible, bool hasSize, float sizeHeight);
	bool es_tile_label_merged(bool hasPos, bool hasSize, float defaultWidth);
	void es_tile_largest_size(const float size[2], const float selected[2], float out[2]);
	bool es_tile_label_shown(bool hasText, bool visible, bool isDefaultPicture);
	bool es_tile_video_hides_picture(bool isDefaultPicture, bool isCover, bool isSelected, bool hasVideo, bool playing, bool fading);
	bool es_tile_slides(bool allowAnimation, bool showing, bool allowAnimations, bool selected, bool hasPosition);

	// Grids of pictures (ImageGridComponent*.inl, ImageGridGroupTemplate.cpp, ImageComponent*.cpp)
	uint8_t es_grid_image_source(EsText source);   // ImageSource of ImageGridComponent.h
	bool es_grid_video_delay_allowed(float delay);
	struct EsGridScrollDirection
	{
		uint8_t center;   // EsGridCenter of es_rust_grid.h
		bool isVertical;
	};
	EsGridScrollDirection es_grid_scroll_direction(EsText direction);
	uint8_t es_grid_center_selection(EsText selection);   // EsGridCenter
	bool es_grid_scroll_loop(uint8_t center, bool hasLoop, bool loop);
	float es_grid_scaled_dimension(float value, float screen);
	void es_grid_auto_layout(const float layout[2], float screenProportion, bool hasCell, float cell, float out[2]);
	bool es_grid_margin_scales(const float margin[2]);
	bool es_grid_padding_scales(const float padding[4]);
	int32_t es_grid_cursor_after_order(const int32_t* order, size_t count, int32_t cursor);

	void es_grid_tile_label(EsText label, bool favorite, bool hasFavoriteMedia, void* out, EsAppend append);
	typedef bool (*EsGridFileExists)(void* context, EsText path);
	struct EsGridTileMediaInput
	{
		EsText label;
		EsText imagePath;
		EsText marqueePath;
		EsText videoPath;
		EsText defaultLogoBackground;
		EsText defaultGameTexture;
		EsText defaultFolderTexture;
		void* filesContext;
		EsGridFileExists fileExists;
		bool favorite;
		bool hasFavoriteMedia;
		bool isAudio;
		bool isVideo;
		bool preloadMedias;
		bool virtualFolder;
		bool folder;
		bool hasMarquee;
		bool isMinSizeTile;
		bool allowVideo;
		uint8_t imageSource;   // ImageSource of ImageGridComponent.h
	};
	struct EsGridTileMediaOutput
	{
		void* label;           // std::string*, given to append
		void* image;
		void* marquee;
		void* video;
		void* forceMarquee;
		EsAppend append;
		bool imageIsDefault;
		bool hasForceMarquee;
		bool forceEmptyMarquee;
		bool updateMarquee;
		bool videoHasDelay;
	};
	void es_grid_tile_media(const EsGridTileMediaInput* input, EsGridTileMediaOutput* output);

	// Videos (VideoComponent*.cpp, VideoVlc*.cpp)
	uint8_t es_video_snapshot_source(EsText source);   // ImageSource
	int32_t es_video_loops(bool hasLoops, float loops);
	float es_clamp_unit(float value);
	bool es_video_show_snapshots(bool showNoVideo, bool showDelay, uint32_t startDelay);
	bool es_video_snapshot_visible(bool showNoVideo, bool pathEmpty, bool isDelayed, float fade, bool showDelay);
	bool es_vlc_audio_muted(bool playAudio, bool screensaverMode, bool videoAudio, bool screensaverVideoMute);
	bool es_vlc_audio_fallback(uint32_t width, uint32_t height, bool isAudio, bool playAudio, bool screensaverMode, bool videoAudio);
	bool es_vlc_start_time(bool hasPlaylist, uint32_t startDelay, bool showSnapshotDelay, bool showSnapshotNoVideo);
	uint8_t es_vlc_start_outcome(bool isPlaying, bool hasVlc, bool videoPreviews, bool pathEmpty);   // 0 cancel, 1 stop, 2 proceed
	bool es_vlc_update_stops(bool videoPreviews, bool isPlaying);
	bool es_vlc_parse_finished(bool isParsing, bool hasMedia, bool parsedStatus);
	bool es_vlc_should_notify_started(bool hasShownContext, bool isPlaying, bool isWaiting);
	bool es_vlc_loop_allowed(bool isPlaying, bool hasPlayer, bool hasMedia, bool isParsing);
	struct EsVlcLoopStep
	{
		int32_t currentLoop;
		bool stop;
	};
	EsVlcLoopStep es_vlc_loop_step(int32_t loops, int32_t currentLoop);
	bool es_vlc_idle(bool isPlaying, bool isWaiting, bool isDelayed);
	bool es_vlc_is_paused(bool isPlaying, bool isWaiting, bool isDelayed, bool hasMedia);
	uint8_t es_vlc_pause_plan(bool isPlaying, bool isWaiting, bool isDelayed, bool hasPlayer, bool hasMedia);   // 0 idle, 1 stop, 2 keep player
	uint8_t es_vlc_resume_plan(bool isPlaying, bool hasPlayer, bool hasMedia);   // 0 playing, 1 restart, 2 keep player
	bool es_vlc_stop_needed(bool hasPlayer, bool hasMedia, bool hasContext);
	bool es_vlc_resize_needed(bool hasTexture, uint32_t width, uint32_t height);
	bool es_vlc_render_allowed(bool plays, bool hasTexture, bool hasVideoPath, bool samePath, bool textureLoaded);
	bool es_vlc_plays(bool isPlaying, bool hasContext, bool isParsing);
	bool es_vlc_has_effect(uint32_t startDelay, bool isAnimated, bool hasScale);
	bool es_vlc_has_own_opacity(bool isAnimated, bool hasOpacity);
	bool es_film_effect_scales(uint8_t effect);   // EsFilmEffect
	bool es_vlc_on_show_pauses_storyboard(bool hasStoryboard, uint32_t startDelay);
	bool es_round_corners_cut(float radius, bool shaderSupports);
	void es_vlc_optimize_bounds(const float screen[2], const float target[2], float out[2]);

	// Status strip and battery indicator (ControllerActivityComponent*.cpp, BatteryIndicatorComponent.cpp)
	struct EsActivityGeometry
	{
		float spacing;
		float size[2];
		float position[3];
	};
	EsActivityGeometry es_activity_default_geometry(const int32_t screen[2], int32_t players);
	struct EsActivityPadStart
	{
		int32_t keyState;
		int32_t timeout;
	};
	EsActivityPadStart es_activity_pad_press(bool isHotkey);
	struct EsActivityPadTick
	{
		int32_t keyState;
		int32_t timeout;
	};
	EsActivityPadTick es_activity_pad_tick(int32_t keyState, int32_t timeout, int32_t delta);
	uint8_t es_activity_side(uint8_t alignment);
	float es_activity_font_size(float height, bool smallScreen);
	struct EsActivityPadInput
	{
		bool present;
		int32_t batteryLevel;
		bool isWheel;
		int32_t keyState;
	};
	struct EsActivityGunInput
	{
		bool isMouse;
		bool isDown;
	};
	enum EsActivityPicture : uint8_t
	{
		ES_ACTIVITY_PICTURE_PAD,
		ES_ACTIVITY_PICTURE_WHEEL,
		ES_ACTIVITY_PICTURE_GUN,
		ES_ACTIVITY_PICTURE_PLANEMODE,
		ES_ACTIVITY_PICTURE_NETWORK,
		ES_ACTIVITY_PICTURE_BATTERY
	};
	enum EsActivityColor : uint8_t
	{
		ES_ACTIVITY_COLOR_NORMAL,
		ES_ACTIVITY_COLOR_ACTIVE,
		ES_ACTIVITY_COLOR_HOTKEY
	};
	enum EsActivityText : uint8_t
	{
		ES_ACTIVITY_TEXT_NONE,
		ES_ACTIVITY_TEXT_PAD_PERCENT,
		ES_ACTIVITY_TEXT_BATTERY_PERCENT
	};
	struct EsActivityItemChoice
	{
		uint8_t picture;     // EsActivityPicture
		uint8_t color;       // EsActivityColor
		uint8_t shape;       // 0: none, 1: square, 2: round
		uint8_t textKind;    // EsActivityText
		int32_t textValue;
	};
	struct EsActivityItemsInput
	{
		uint32_t view;   // ControllerActivityComponent::ActivityView bits
		bool showControllerActivity;
		bool showControllerBattery;
		bool showNetwork;
		bool networkConnected;
		bool planeModeEnabled;
		bool hasPlaneModeImage;
		bool hasNetworkImage;
		bool batteryHas;
		int32_t batteryLevel;
		bool hasBatteryImage;
		EsText showBattery;
		const EsActivityPadInput* pads;
		size_t padCount;
		const EsActivityGunInput* guns;
		size_t gunCount;
	};
	void es_activity_items(const EsActivityItemsInput* input, void* out, void (*add)(void* out, const EsActivityItemChoice* item));
	bool es_activity_has_text(const EsActivityItemsInput* input);
	void es_activity_apply(EsComponent* component, const EsFont* font, float spacing, uint32_t colorShift, uint8_t side, bool debugImage, const EsActivityItemsInput* input, const EsTexture* const pictures[6], const uint32_t colors[3]);
	struct EsBatteryIndicatorPlace
	{
		float position[2];
		float size[2];
	};
	EsBatteryIndicatorPlace es_battery_indicator_place(const float screen[2], bool smallScreen);
	struct EsBatteryChangePlan
	{
		bool apply;
		bool clearBattery;
		bool resetFont;
		bool resetPicture;
	};
	EsBatteryChangePlan es_battery_change_plan(bool hasBatteryView, bool oldHas, bool oldCharging, int32_t oldLevel, bool newHas, bool newCharging, int32_t newLevel);

	// Frame behind a nine patch (FrameBehind.cpp, NinePatchComponent*.cpp)
	struct EsFrameBehindPlan
	{
		float left;
		float top;
		float width;
		float height;
		int32_t x;
		int32_t y;
		int32_t w;
		int32_t h;
		int32_t clipLeft;
		int32_t clipTop;
		int32_t clipWidth;
		int32_t clipHeight;
	};
	EsFrameBehindPlan es_frame_behind_plan(const int32_t rect[4], const float corner[2], const int32_t screen[2]);
	bool es_frame_behind_forgets(bool kept, bool animated);
	bool es_nine_patch_padding_scales(const float padding[4]);

	// Small rules of the other components
	void es_async_notification_position(const float screen[2], const float size[2], float out[2]);
	void es_volume_info_position(const float screen[2], float out[2]);
	uint8_t es_switch_text_value(bool isOn, bool hasAuto, bool isAuto);   // 0 false, 1 true, 2 auto
	struct EsSwitchSetValue
	{
		bool isAuto;
		bool updateOn;
		bool isOn;
	};
	EsSwitchSetValue es_switch_set_value(bool hasAuto, EsText value);
	uint8_t es_switch_say_choice(bool isOn, bool hasAuto, bool isAuto);   // 0 auto, 1 enabled, 2 disabled
	bool es_button_press_allowed(bool enabled, bool hasFunction);
	float es_slider_width(float screenWidth, bool smallScreen);
	bool es_image_is_template_path(EsText path);
	uint8_t es_image_playlist_kind(EsText extensionLower);   // 0 none, 1 animated, 2 m3u
	uint8_t es_image_load_choice(bool pathEmpty, bool checkFileExists, bool pathExists, bool defaultNonEmpty, bool defaultExists, bool playlistHasCache);   // 0 none, 1 default, 2 cache, 3 path
	uint8_t es_image_load_file_choice(EsText path, bool checkFileExists, EsText defaultPath, bool playlistHasCache, void* context, EsPathExists fileExists);
	bool es_image_can_wait(bool isLoadedFirst, bool dynamic, bool fades);
	bool es_image_default_path_shown(EsText oldDefault, EsText newPath, bool pathEmpty, bool newPathExists);
	struct EsPlaylistTick
	{
		bool advance;
		float timer;
	};
	EsPlaylistTick es_playlist_tick(float timer, int32_t delta, int32_t delay);
	int8_t es_text_horizontal_side(uint8_t alignment);
	int8_t es_text_vertical_side(uint8_t alignment);
	uint8_t es_text_auto_scroll_mode(EsText value);
	uint8_t es_text_multi_line_mode(EsText value);
	size_t es_text_single_line_length(EsText text, bool singleLine);
	void es_text_font_choice(EsText path, int32_t size, bool hasFont, int32_t currentSize, EsText currentPath, EsText defaultPath, int32_t mediumSize, int32_t* outSize, void* outPath, EsAppend append);
	int8_t es_align_horizontal_from_theme(EsText name);   // -1 unknown, else Alignment
	int8_t es_align_vertical_from_theme(EsText name);
	void es_help_hit_area(const int32_t rect[4], bool hasFont, float fontHeight, int32_t screenHeight, float positionY, int32_t out[4]);
}

#endif   // ES_RUST_CORE_COMPONENTS_B_H
