#pragma once
#ifndef ES_RUST_UI_VIEWS_H
#define ES_RUST_UI_VIEWS_H

// The part of es_rust.h for the navigation of the views of the systems and the lists of games
// (es-utils/src/view_navigation.rs, system_navigation.rs, game_list_view.rs and game_details.rs).

#include "es_rust_game_details.h"
#include "es_rust_game_list.h"
#include "es_rust_text.h"

enum class EsStartSystem : uint8_t
{
	Requested,
	First,
};

enum class EsStartView : uint8_t
{
	SystemView,
	GameList,
};

struct EsStartChoice
{
	EsStartSystem system;
	EsStartView view;
};

enum class EsVersionPick : uint8_t
{
	Given,
	Default,
	Selector,
};

enum class EsGameViewerKind : uint8_t
{
	None,
	Video,
	Pdf,
	Images,
};

struct EsSaveStateHost
{
	void* context;
	bool (*isEnabled)(void* context);
	void (*mode)(void* context, void* out, EsAppend append);
	bool (*hasSaves)(void* context);
};

struct EsViewerHost
{
	void* context;
	bool (*isVideo)(void* context);
	bool (*isDocument)(void* context);
	bool (*isAudio)(void* context);
	bool (*imageExists)(void* context);
};

struct EsNetplayHost
{
	void* context;
	bool (*isLocked)(void* context);
	bool (*isEnabled)(void* context);
	bool (*isConnected)(void* context);
	bool (*supportsNetplay)(void* context);
	bool (*autoCreateLobby)(void* context);
};

struct EsRommSavesHost
{
	void* context;
	bool (*isEnabled)(void* context);
	bool (*hasSaveState)(void* context);
	bool (*isLocked)(void* context);
	int32_t (*romId)(void* context);
	bool (*consumeChecked)(void* context);
};

struct EsViewFiles
{
	void* context;
	size_t (*count)(void* context);
	bool (*hasVideo)(void* context, size_t index);
	bool (*hasThumbnail)(void* context, size_t index);
};

enum class EsSystemsNavAction : uint8_t
{
	None,
	Netplay,
	NavigationBar,
	Search,
	Launch,
	Random,
	Previous,
	Next,
	Achievements,
};

enum class EsSystemsListKind : uint8_t
{
	None,
	TextList,
	Carousel,
};

struct EsSystemKeys
{
	bool left;
	bool right;
	bool up;
	bool down;
	bool pageUp;
	bool pageDown;
	bool mappedPageUp;
	bool mappedPageDown;
	bool l2;
	bool r2;
};

enum class EsSystemMoveKind : uint8_t
{
	None,
	By,
	FastForward,
	FastBackward,
	Recenter,
};

struct EsSystemMove
{
	EsSystemMoveKind kind;
	int32_t by;
};

enum class EsFastGroup : uint8_t
{
	TenFurther,
	Manufacturer,
	Hardware,
};

enum class EsBarKind : uint8_t
{
	None,
	Letter,
	Manufacturer,
	Hardware,
	Decade,
};

struct EsBarSystem
{
	bool visible;
	bool isCollection;
	EsText fullName;
	EsText manufacturer;
	EsText hardwareType;
	int32_t releaseYear;
};

struct EsBarSystems
{
	const EsBarSystem* items;
	size_t count;
};

struct EsBarEntry
{
	EsText label;
	EsText description;
	int32_t index;
	bool selected;
};

enum class EsSystemsInfoKind : uint8_t
{
	Configuration,
	Count,
	Collections,
	Items,
	Games,
};

struct EsSystemsInfo
{
	EsSystemsInfoKind kind;
	int32_t count;
};

struct EsSystemsInfoHost
{
	void* context;
	bool (*isGameSystem)(void* context);
	bool (*isGroupSystem)(void* context);
	int32_t (*gameCount)(void* context);
	bool (*isBundle)(void* context);
	int32_t (*collectionCount)(void* context);
	bool (*isPlatformIgnore)(void* context);
	bool (*isCollection)(void* context);
};

enum class EsGameListEntryKind : uint8_t
{
	Game,
	Folder,
	Placeholder,
	Other,
};

enum class EsSelectedAction : uint8_t
{
	None,
	Back,
	Launch,
	Folder,
};

enum class EsGameListViewKind : uint8_t
{
	Basic,
	Detailed,
	Grid,
	Carousel,
};

enum class EsQuickButton : uint8_t
{
	Left,
	Right,
	L2,
	R2,
};

struct EsQuickButtons
{
	EsQuickButton right;
	EsQuickButton left;
};

struct EsParentFolderChild
{
	EsText path;
	EsText image;
};

struct EsParentFolderChilds
{
	const EsParentFolderChild* items;
	size_t count;
};

enum class EsGameListMediaTarget : uint8_t
{
	None,
	AllMedias,
	Achievements,
	Video,
	Manual,
	Map,
};

struct EsSystemNameHost
{
	void* context;
	bool (*isGameSystem)(void* context);
	bool (*isCollection)(void* context);
	bool (*collectionShowSystemInfo)(void* context);
	void (*folderViewMode)(void* context, void* out, EsAppend append);
};

struct EsGameMediaHost
{
	void* context;
	bool (*isPreloaded)(void* context);
	bool (*pathNonEmpty)(void* context);
	bool (*exists)(void* context);
};

struct EsGameSaveStateHost
{
	void* context;
	bool (*isEnabled)(void* context);
	bool (*hasSaves)(void* context);
};

struct EsFolderPictureFlags
{
	bool hasVideo;
	bool videoShowsSnapshots;
	bool hasThumbs;
	bool isVideoView;
	bool hasThumbnail;
	bool thumbnailHasImage;
};

struct EsFolderPicturePlan
{
	bool usesVideo;
	bool videoGrid;
	bool videoBeforePicture;
	bool setThumbnail;
	bool setImageMain;
};

enum class EsLaunchMedia : uint8_t
{
	None,
	Video,
	Image,
	Thumbnail,
};

extern "C"
{
	void es_view_startup_system(EsText setting, EsText last, void* out, EsAppend append);
	bool es_view_start_candidate(EsText requested);
	EsStartChoice es_view_start(EsText requested, bool found, bool isGroupChild, bool startOnGameList);

	bool es_view_destination_is_bundle(bool isCollection, bool hasBundle, int32_t systemId);
	EsVersionPick es_view_pick_version(bool versionSelected, bool hasVersions, bool askAtLaunch);

	bool es_view_ask_save_state_at_launch(const EsSaveStateHost* host, bool force);
	EsGameViewerKind es_view_game_viewer(const EsViewerHost* host);
	int32_t es_view_netplay_mode(const EsNetplayHost* host, int32_t mode);
	bool es_view_needs_romm_saves_check(const EsRommSavesHost* host);
	int32_t es_view_volume_step(int32_t volume, int32_t increment);

	EsSystemsNavAction es_systems_named_action(EsText name);
	EsSystemMove es_systems_move_action(EsSystemsListKind kind, bool horizontal, bool isZero, bool quick, const EsSystemKeys* keys);
	EsFastGroup es_systems_fast_group(EsText sort, bool manufacturerSupported, int32_t cursor, int32_t count);
	EsBarKind es_systems_bar_kind(EsText sort, bool manufacturerSupported, bool hasGridGroups);
	void es_systems_bar_entries(EsBarKind kind, EsBarSystems systems, int32_t selected, EsText collections, EsText unknown, void* out,
	    void (*add)(void* out, const EsBarEntry* entry));
	EsSystemsInfo es_systems_information(const EsSystemsInfoHost* host, bool countOnly);

	EsSelectedAction es_game_list_selected_action(bool hasStack, EsGameListEntryKind kind, bool isParent);
	EsQuickButtons es_game_list_quick_buttons(EsGameListViewKind kind, bool horizontalCarousel);
	bool es_game_list_starts_on_parent(bool showParentFolder, bool hasStack, size_t count, size_t cursor);
	void es_game_list_parent_folder_image(size_t stackSize, bool isGroupChild, EsText themeLogo, EsText startPath,
	    EsParentFolderChilds children, void* out, EsAppend append);
	EsGameListMediaTarget es_game_list_media_target(EsGameListAction action);
	int32_t es_game_list_cheevo_id(EsText value);
	bool es_game_list_is_pdf(EsText path);
	bool es_game_list_binding_is_game_media(EsText binding);
	bool es_game_list_shows_game_media(EsText binding, bool hasMedia);

	EsFolderPicturePlan es_folder_picture_plan(const EsFolderPictureFlags* flags);
	size_t es_folder_grid_cells(size_t count, int32_t (*cells)[2]);
	void es_folder_grid_cell_size(const float target[2], float size[2]);
	EsLaunchMedia es_game_launch_media(bool video, bool image, bool thumbnail);

	uint8_t es_game_view_find_kind(bool looksForVideos, bool looksForThumbnails, uint8_t otherwise, const EsViewFiles* files);

	bool es_game_name_system_name_shown(const EsSystemNameHost* host);
	bool es_game_name_entry_shows_system(bool showSystemName, bool isInCollections, bool systemIsGameSystem);

	bool es_game_media_exists(const EsGameMediaHost* host);
	EsGameAnswer es_game_save_state_fact(const EsGameSaveStateHost* host);
	bool es_game_has_several_systems(bool isCollection, bool isGameSystem);
	void es_game_value_or_unknown(EsText value, EsText unknown, void* out, EsAppend append);
	void es_game_favorite_text(bool favorite, EsText yes, EsText no, void* out, EsAppend append);
	void es_game_players_text(EsText value, bool singleDigit, EsText unknown, void* out, EsAppend append);
}

#endif   // ES_RUST_UI_VIEWS_H
