#pragma once
#ifndef ES_RUST_UI_FINAL_VIEWS_H
#define ES_RUST_UI_FINAL_VIEWS_H

// The last rules of the views and of the pages of the interface (es-utils/src/ui_final_views.rs): the elements and
// transitions of the view of the systems, the navigation of the lists of games, the genesis of their placeholders
// and the layout and visibility of the details of a game.

#include "es_rust_details_motion.h"
#include "es_rust_ui_views.h"

enum class EsFinalSystemLayout : uint8_t
{
	Carousel,
	TextList,
	ImageGrid,
};

struct EsFinalSystemTransition
{
	float speed;
	bool horizontal;
};

enum class EsFinalExtraPlaylist : uint8_t
{
	None,
	Random,
	M3u,
};

enum class EsFinalRandomImage : uint8_t
{
	None,
	Image,
	Thumbnail,
	Marquee,
	Fanart,
	Titleshot,
};

struct EsFinalSystemHelpPlan
{
	bool xNetplay;
	bool yQuickSearch;
	bool yRandom;
	bool navigationBar;
	bool files;
};

struct EsFinalSystemLayoutMetrics
{
	float carouselX;
	float carouselY;
	float carouselWidth;
	float carouselHeight;
	float infoX;
	float infoY;
	float infoWidth;
	float infoHeight;
};

enum class EsFinalChangedList : uint8_t
{
	Parent,
	RootAndClearStack,
};

enum class EsFinalBackAction : uint8_t
{
	PopStack,
	ClosePopup,
	Leave,
};

enum class EsFinalBackFolder : uint8_t
{
	Parent,
	GroupRoot,
	None,
};

enum class EsFinalLeaveTarget : uint8_t
{
	GroupParent,
	CollectionView,
	SelfSystem,
};

enum class EsFinalFilterOperation : uint8_t
{
	Clear,
	Set,
};

struct EsFinalParentFolderChoice
{
	bool copiesMedia;
	bool usesSystemLogo;
};

struct EsFinalCollectionChild
{
	EsText name;
	bool isFolder;
};

struct EsFinalGameLetterEntry
{
	EsText name;
	bool isGame;
};

struct EsFinalLayoutRect
{
	float x;
	float y;
	float width;
	float height;
};

struct EsFinalSplitLayout
{
	float x;
	float width;
};

struct EsFinalBiosHost
{
	void* context;
	size_t (*count)(void* context);
	void (*systemName)(void* context, size_t system, void* out, EsAppend append);
	size_t (*fileCount)(void* context, size_t system);
	void (*fileStatus)(void* context, size_t system, size_t file, void* out, EsAppend append);
};

extern "C"
{
	// The view of the systems: its elements, transitions, extras and help bar
	EsFinalSystemLayout es_final_system_layout(bool hasTextList, bool hasImageGrid);
	void es_final_system_transition(EsText defaultKind, float defaultSpeed, bool defaultHorizontal, bool hasView,
	    EsText viewKind, float viewSpeed, EsText viewDirection, EsFinalSystemTransition* transition, void* out,
	    EsAppend append);
	bool es_final_is_static_background(EsText name);
	EsFinalExtraPlaylist es_final_video_playlist(EsText path);
	EsFinalRandomImage es_final_random_image(EsText path);
	EsFinalSystemHelpPlan es_final_system_help_plan(bool netplay, bool hasAllSystem, bool manufacturerSupported, bool hasGroups,
	    bool fullMode);
	EsFinalSystemLayoutMetrics es_final_system_layout_metrics(const float screen[2], float infoLetterHeight);
	float es_final_navigation_bar_width(float screenWidth, float letterSWidth);
	int32_t es_final_active_entry(int32_t cursor, int32_t count);
	bool es_final_activate_extras(bool activate, bool showing, bool screensaver, bool disabled);
	bool es_final_is_background_extra(EsText tag);
	bool es_final_is_wall_extra(bool tiled, float x, float y, float z, float width, float height, float screenWidth,
	    float screenHeight);
	EsText es_final_story_name(EsStory story);
	size_t es_final_running_story_count();
	EsText es_final_running_story_name(size_t index);

	// Navigation between the views and the lists
	int32_t es_final_collection_child(EsText target, const EsFinalCollectionChild* children, size_t count);
	int32_t es_final_placed_index(int32_t id, int32_t turn, int32_t count);
	bool es_final_immediate_transition(bool force, EsText style);
	uint8_t es_final_fade_color(float fade);
	bool es_final_missing_bios(const EsFinalBiosHost* host, EsText target);
	bool es_final_launch_reports_success(EsText sourceSystemName);

	// Navigation, placeholders and letters of the lists of games
	EsFinalChangedList es_final_changed_list(bool cursorIsPlaceholder);
	bool es_final_shows_parent_folder(bool showParentFolder, bool hasStack);
	bool es_final_can_enter_folder(bool hasFolder, size_t childCount);
	EsFinalBackAction es_final_back_action(size_t stackSize, bool hasPopup);
	EsFinalBackFolder es_final_back_folder(bool hasParent, bool hasGroupParent);
	bool es_final_repopulate_uses_top(size_t stackSize, bool topIsFolder);
	EsFinalLeaveTarget es_final_leave_target(bool isGroupChild, bool isCollection);
	bool es_final_header_uses_stack(bool hasStack, bool isGameSystem, bool isGroupSystem);
	EsFinalFilterOperation es_final_favorites_filter(bool isFiltered);
	int32_t es_final_random_index(size_t total, int32_t random);
	void es_final_letters_of_games(const EsFinalGameLetterEntry* entries, size_t count, void* out,
	    void (*add)(void* out, EsText letter));
	EsFinalParentFolderChoice es_final_parent_folder_choice(size_t stackSize, EsText neighborName, EsText systemName,
	    void* out, EsAppend append);
	void es_final_named_template(EsText textTemplate, EsText name, void* out, EsAppend append);
	void es_final_bracketed(EsText text, void* out, EsAppend append);
	void es_final_prefix_space(EsText prefix, EsText label, void* out, EsAppend append);
	int32_t es_final_first_existing(EsTexts paths, void* context, bool (*exists)(void* context, EsText path));

	// Details of a game: themed medias, layout and visibility
	bool es_final_themed_image_should_load(bool forceLoad, bool hasElement, size_t properties, bool hasVisible,
	    bool visible);
	EsFinalLayoutRect es_final_basic_list_layout(const float size[2]);
	EsFinalSplitLayout es_final_split_list_layout(float width);
	EsFinalLayoutRect es_final_detail_image_layout(const float size[2], float listY);
	EsFinalLayoutRect es_final_detail_video_layout(const float size[2]);
	EsFinalLayoutRect es_final_description_layout(const float size[2]);
	float es_final_description_y_after_metadata(float bottom, float screenHeight);
	void es_final_flag_image(EsText flag, bool isGame, void* out, EsAppend append);
	bool es_final_loads_themed_extras(bool hasFile, bool isClearing, bool isDeactivating, bool mediaOnly);
	uint8_t es_final_fade_full_opacity(bool comes, uint8_t currentOpacity);
	EsText es_final_quick_button_name(EsQuickButton button);
}

#endif   // ES_RUST_UI_FINAL_VIEWS_H
