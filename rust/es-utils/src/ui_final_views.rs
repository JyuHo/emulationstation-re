//! The last rules of the views and of the pages of the interface that were still in C++: the theme elements of
//! the view of the systems, the navigation between the lists of games, the places of the details of a game and
//! the texts of the placeholders.

use crate::details_motion::Story;
use crate::game_list_view::Button;
use crate::letters;
use crate::path;

/// What the theme of the systems gives to its view: a text list, an image grid or the carousel.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum SystemLayout {
    Carousel,
    TextList,
    ImageGrid,
}

/// The kind of the view that the elements of the theme ask for. The text list wins over the image grid, as it did
/// in `SystemView::getViewElements`.
pub fn system_layout(has_text_list: bool, has_image_grid: bool) -> SystemLayout {
    if has_text_list {
        SystemLayout::TextList
    } else if has_image_grid {
        SystemLayout::ImageGrid
    } else {
        SystemLayout::Carousel
    }
}

/// The speed and the direction of the transition between two systems.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct SystemTransition {
    pub speed: f32,
    /// The extras move from left to right instead of from top to bottom.
    pub horizontal: bool,
}

/// The transition of the view of the systems: the one of the carousel, then the attributes of the `<view name="system">`
/// when it asks for another one. An empty kind or direction keeps the one that is there, and a negative speed too.
pub fn system_transition<'a>(
    default_kind: &'a [u8],
    default_speed: f32,
    default_horizontal: bool,
    has_view: bool,
    view_kind: &'a [u8],
    view_speed: f32,
    view_direction: &'a [u8],
) -> (&'a [u8], SystemTransition) {
    let mut transition = SystemTransition {
        speed: default_speed,
        horizontal: default_horizontal,
    };
    let mut kind = default_kind;
    if has_view {
        if !view_kind.is_empty() {
            kind = view_kind;
        }
        if view_speed >= 0.0 {
            transition.speed = view_speed;
        }
        if !view_direction.is_empty() {
            transition.horizontal = view_direction != b"vertical";
        }
    }
    (kind, transition)
}

/// Whether a theme element of the system view is a static background to keep apart.
pub fn is_static_background(name: &[u8]) -> bool {
    name.starts_with(b"staticBackground")
}

/// The playlist that a video extra of a system opens, from its path.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ExtraPlaylist {
    None,
    Random,
    M3u,
}

pub fn video_playlist(path: &[u8]) -> ExtraPlaylist {
    if path.starts_with(b"{random") {
        ExtraPlaylist::Random
    } else if path::extension(path, true).eq_ignore_ascii_case(b".m3u") {
        ExtraPlaylist::M3u
    } else {
        ExtraPlaylist::None
    }
}

/// The random playlist that an image extra of a system opens, from its path.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RandomImage {
    None,
    Image,
    Thumbnail,
    Marquee,
    Fanart,
    Titleshot,
}

pub fn random_image(path: &[u8]) -> RandomImage {
    if !path.starts_with(b"{random") {
        return RandomImage::None;
    }
    match path {
        b"{random:thumbnail}" => RandomImage::Thumbnail,
        b"{random:marquee}" => RandomImage::Marquee,
        b"{random:fanart}" => RandomImage::Fanart,
        b"{random:titleshot}" => RandomImage::Titleshot,
        _ => RandomImage::Image,
    }
}

/// The help bar of the view of the systems.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct SystemHelpPlan {
    /// The X button opens NetPlay instead of drawing a random system.
    pub x_netplay: bool,
    /// The Y button opens the quick search, or draws a random system when it does not.
    pub y_quick_search: bool,
    pub y_random: bool,
    pub navigation_bar: bool,
    pub files: bool,
}

pub fn system_help_plan(
    netplay: bool,
    has_all_system: bool,
    manufacturer_supported: bool,
    has_groups: bool,
    full_mode: bool,
) -> SystemHelpPlan {
    SystemHelpPlan {
        x_netplay: netplay,
        y_quick_search: netplay || has_all_system,
        y_random: !netplay && !has_all_system,
        navigation_bar: manufacturer_supported && !has_groups,
        files: full_mode,
    }
}

/// The places of the default elements of the view of the systems, before the theme moves them.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct SystemLayoutMetrics {
    pub carousel_x: f32,
    pub carousel_y: f32,
    pub carousel_width: f32,
    pub carousel_height: f32,
    pub info_x: f32,
    pub info_y: f32,
    pub info_width: f32,
    pub info_height: f32,
}

pub fn system_layout_metrics(screen: [f32; 2], info_letter_height: f32) -> SystemLayoutMetrics {
    let carousel_width = screen[0];
    let carousel_height = 0.2325_f32 * screen[1];
    let carousel_y = 0.5_f32 * (screen[1] - carousel_height);
    let info_height = info_letter_height * 2.2_f32;
    SystemLayoutMetrics {
        carousel_x: 0.0,
        carousel_y,
        carousel_width,
        carousel_height,
        info_x: 0.0,
        info_y: carousel_y + carousel_height - 0.2_f32,
        info_width: screen[0],
        info_height,
    }
}

/// The width of the navigation bar of the systems: at most half of the screen, and at least a third.
pub fn navigation_bar_width(screen_width: f32, letter_s_width: f32) -> f32 {
    let width = (screen_width * 0.5).min(letter_s_width * 31.0);
    width.max(screen_width / 3.0)
}

/// The place of an entry of the view of the systems, or -1 when the cursor is outside its entries.
pub fn active_entry(cursor: i32, count: i32) -> i32 {
    if cursor < 0 || cursor >= count {
        -1
    } else {
        cursor
    }
}

/// Whether the extras of the selected system are shown.
pub fn activate_extras(activate: bool, showing: bool, screensaver: bool, disabled: bool) -> bool {
    activate && showing && !screensaver && !disabled
}

/// Whether the tag of an extra is one of the backgrounds of a system.
pub fn is_background_extra(tag: &[u8]) -> bool {
    tag == b"background" || tag.starts_with(b"bg-") || tag.starts_with(b"bg_")
}

/// Whether an extra is a picture repeated over the whole screen.
pub fn is_wall_extra(tiled: bool, position: [f32; 3], size: [f32; 2], screen: [f32; 2]) -> bool {
    tiled && position == [0.0, 0.0, 0.0] && size == screen
}

/// The name of a storyboard in the themes. The unnamed one and none have none.
pub fn story_name(story: Story) -> &'static [u8] {
    match story {
        Story::Activate => b"activate",
        Story::ActivateNext => b"activateNext",
        Story::ActivatePrevious => b"activatePrev",
        Story::Deactivate => b"deactivate",
        Story::DeactivateNext => b"deactivateNext",
        Story::DeactivatePrevious => b"deactivatePrev",
        Story::Open => b"open",
        Story::None | Story::Unnamed => b"",
    }
}

/// The storyboards whose running state tells that the components still move.
pub const RUNNING_STORIES: [&[u8]; 6] = [
    b"activate",
    b"activateNext",
    b"activatePrev",
    b"deactivate",
    b"deactivateNext",
    b"deactivatePrev",
];

/// The folder of a collection in the bundle of the custom collections, or -1.
pub fn collection_child<'a>(
    target: &[u8],
    children: impl IntoIterator<Item = (&'a [u8], bool)>,
) -> Option<usize> {
    children
        .into_iter()
        .position(|(name, is_folder)| is_folder && name == target)
}

/// The place of a list of games on the screen when the lists turn so that this one is in the middle.
pub fn placed_index(id: i32, turn: i32, count: i32) -> i32 {
    if count == 0 {
        return 0;
    }
    let value = i64::from(id) + i64::from(turn) + i64::from(count);
    (value % i64::from(count)) as i32
}

/// Whether the view goes to its destination without waiting for the current transition to finish.
pub fn immediate_transition(force: bool, style: &[u8]) -> bool {
    force || style == b"fade"
}

/// The opacity of the black fade of a view, from 0 to 255.
pub fn fade_color(fade: f32) -> u8 {
    (fade * 255.0) as u8
}

/// A system as the missing BIOS check sees it.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BiosSystem {
    pub name: Vec<u8>,
    pub statuses: Vec<Vec<u8>>,
}

/// Whether the first system that has this name has at least one file whose status is `MISSING`.
pub fn missing_bios(target: &[u8], systems: &[BiosSystem]) -> bool {
    let Some(system) = systems.iter().find(|system| system.name == target) else {
        return false;
    };
    system.statuses.iter().any(|status| status == b"MISSING")
}

/// Whether a successful launch of a game of this system keeps the current view as it is.
pub fn launch_reports_success(source_system_name: &[u8]) -> bool {
    source_system_name == b"windows_installers"
}

/// What a list of games shows again when one of its files changed.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ChangedList {
    /// The children of the parent of the cursor.
    Parent,
    /// The root list, with the stack of the folders cleared.
    RootAndClearStack,
}

pub fn changed_list(cursor_is_placeholder: bool) -> ChangedList {
    if cursor_is_placeholder {
        ChangedList::RootAndClearStack
    } else {
        ChangedList::Parent
    }
}

/// Whether a list adds the parent folder `..` at its beginning.
pub fn shows_parent_folder(show_parent_folder: bool, has_stack: bool) -> bool {
    show_parent_folder && has_stack
}

/// Whether the list enters a folder.
pub fn can_enter_folder(has_folder: bool, child_count: usize) -> bool {
    has_folder && child_count != 0
}

/// What the back action of a list does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum BackAction {
    /// Leaves the folder that was entered.
    PopStack,
    /// Closes the popup list and goes back to its parent view.
    ClosePopup,
    /// Leaves the list for the view of the systems.
    Leave,
}

pub fn back_action(stack_size: usize, has_popup: bool) -> BackAction {
    if stack_size > 0 {
        BackAction::PopStack
    } else if has_popup {
        BackAction::ClosePopup
    } else {
        BackAction::Leave
    }
}

/// Where the list goes back to when it leaves a folder.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum BackFolder {
    Parent,
    /// The root of the group of the system when the folder has no parent.
    GroupRoot,
    None,
}

pub fn back_folder(has_parent: bool, has_group_parent: bool) -> BackFolder {
    if has_parent {
        BackFolder::Parent
    } else if has_group_parent {
        BackFolder::GroupRoot
    } else {
        BackFolder::None
    }
}

/// Whether the list that is made again is the one of the folder at the top of the stack.
pub fn repopulate_uses_top(stack_size: usize, top_is_folder: bool) -> bool {
    stack_size > 0 && top_is_folder
}

/// The system that the view of the systems shows when a list leaves.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum LeaveTarget {
    GroupParent,
    CollectionView,
    SelfSystem,
}

pub fn leave_target(is_group_child: bool, is_collection: bool) -> LeaveTarget {
    if is_group_child {
        LeaveTarget::GroupParent
    } else if is_collection {
        LeaveTarget::CollectionView
    } else {
        LeaveTarget::SelfSystem
    }
}

/// Whether the header of a list shows the system of the folder at the top of the stack.
pub fn header_uses_stack(has_stack: bool, is_game_system: bool, is_group_system: bool) -> bool {
    has_stack && (!is_game_system || is_group_system)
}

/// What the favorites toggle does with the filter of the list.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum FilterOperation {
    Clear,
    Set,
}

pub fn favorites_filter(is_filtered: bool) -> FilterOperation {
    if is_filtered {
        FilterOperation::Clear
    } else {
        FilterOperation::Set
    }
}

/// The entry of a list that the random action chooses, or -1 when the random number is not one of its entries.
pub fn random_index(total: usize, random: i32) -> i32 {
    if random >= 0 && (random as usize) < total {
        random
    } else {
        -1
    }
}

/// The first letters of the games of a list, sorted. `is_game` tells the games apart from the folders and placeholders.
pub fn letters_of_games(entries: &[(&[u8], bool)]) -> Vec<Vec<u8>> {
    let names: Vec<&[u8]> = entries
        .iter()
        .filter(|(_, is_game)| *is_game)
        .map(|(name, _)| *name)
        .collect();
    letters::letters(&names).into_iter().collect()
}

/// What the parent folder `..` of a list takes: its destination and whose medias it copies.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct ParentFolderChoice {
    pub copies_media: bool,
    pub uses_system_logo: bool,
}

/// The destination of the parent folder `..` and whether it copies the medias of the folder above it or uses the logo
/// of the system. `neighbor_name` is the name of the folder above the one that is left, used after the first level.
pub fn parent_folder_choice<'a>(
    stack_size: usize,
    neighbor_name: &'a [u8],
    system_name: &'a [u8],
) -> (ParentFolderChoice, &'a [u8]) {
    let copies_media = stack_size > 1;
    (
        ParentFolderChoice {
            copies_media,
            uses_system_logo: stack_size <= 1,
        },
        if copies_media {
            neighbor_name
        } else {
            system_name
        },
    )
}

/// A translated template whose `%s` is replaced by a name, and `%%` by `%`, like `Utils::String::format`.
pub fn named_template(template: &[u8], name: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(template.len() + name.len());
    let mut at = 0;
    while at < template.len() {
        let rest = &template[at..];
        if rest.starts_with(b"%s") {
            out.extend_from_slice(name);
            at += 2;
        } else if rest.starts_with(b"%%") {
            out.push(b'%');
            at += 2;
        } else {
            out.push(rest[0]);
            at += 1;
        }
    }
    out
}

/// A text between angle brackets, for the placeholder of an empty list.
pub fn bracketed(text: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(text.len() + 2);
    out.push(b'<');
    out.extend_from_slice(text);
    out.push(b'>');
    out
}

/// Two texts separated by a space.
pub fn prefix_space(prefix: &[u8], label: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(prefix.len() + 1 + label.len());
    out.extend_from_slice(prefix);
    out.push(b' ');
    out.extend_from_slice(label);
    out
}

/// The first path that exists, or None. The paths are tried in their order and the search stops at the first one
/// that exists.
pub fn first_existing(paths: &[&[u8]], mut exists: impl FnMut(&[u8]) -> bool) -> Option<usize> {
    paths.iter().position(|path| exists(path))
}

/// Whether a themed image of the details is created: it is forced, or the theme has a visible element with properties.
pub fn themed_image_should_load(
    force_load: bool,
    has_element: bool,
    properties: usize,
    has_visible: bool,
    visible: bool,
) -> bool {
    force_load || (has_element && properties > 0 && (!has_visible || visible))
}

/// The place and width of a list beside the details.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct SplitLayout {
    pub x: f32,
    pub width: f32,
}

/// A place and a size on the screen.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct LayoutRect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}

const DETAIL_PADDING: f32 = 0.01;

/// The place of a simple list of games: below the header, on the whole width.
pub fn basic_list_layout(size: [f32; 2]) -> LayoutRect {
    LayoutRect {
        x: 0.0,
        y: size[1] * 0.2,
        width: size[0],
        height: size[1] * 0.8,
    }
}

/// Where the list of a detailed or video view starts, at the right of the details.
pub fn split_list_layout(width: f32) -> SplitLayout {
    SplitLayout {
        x: width * (0.50 + DETAIL_PADDING),
        width: width * (0.50 - DETAIL_PADDING),
    }
}

/// The picture of the details, at the left of the list.
pub fn detail_image_layout(size: [f32; 2], list_y: f32) -> LayoutRect {
    LayoutRect {
        x: size[0] * 0.25,
        y: list_y + size[1] * 0.2125,
        width: size[0] * (0.50 - 2.0 * DETAIL_PADDING),
        height: size[1] * 0.4,
    }
}

/// The video of the details.
pub fn detail_video_layout(size: [f32; 2]) -> LayoutRect {
    LayoutRect {
        x: size[0] * 0.25,
        y: size[1] * 0.4,
        width: size[0] * (0.5 - 2.0 * DETAIL_PADDING),
        height: size[1] * 0.4,
    }
}

/// The description of the details, under the metadata rows.
pub fn description_layout(size: [f32; 2]) -> LayoutRect {
    let y = size[1] * 0.65;
    LayoutRect {
        x: size[0] * DETAIL_PADDING,
        y,
        width: size[0] * (0.50 - 2.0 * DETAIL_PADDING),
        height: size[1] - y,
    }
}

/// The height of the description after the metadata rows.
pub fn description_y_after_metadata(bottom: f32, screen_height: f32) -> f32 {
    bottom + screen_height * 0.01
}

/// The image of the flag of a game, or the folder icon for a folder.
pub fn flag_image(flag: &[u8], is_game: bool) -> Vec<u8> {
    if is_game {
        let mut path = Vec::with_capacity(8 + flag.len() + 4);
        path.extend_from_slice(b":/flags/");
        path.extend_from_slice(flag);
        path.extend_from_slice(b".png");
        path
    } else {
        b":/folder.svg".to_vec()
    }
}

/// Whether the controls of the details load the theme extras of the selected file before updating them.
pub fn loads_themed_extras(
    has_file: bool,
    is_clearing: bool,
    is_deactivating: bool,
    media_only: bool,
) -> bool {
    has_file && !is_clearing && !is_deactivating && !media_only
}

/// The opacity at the start of a fade: full when the component comes, its current one when it goes.
pub fn fade_full_opacity(comes: bool, current: u8) -> u8 {
    if comes {
        255
    } else {
        current
    }
}

/// The name of a quick button of the lists, as an input name.
pub fn quick_button_name(button: Button) -> &'static [u8] {
    match button {
        Button::Left => b"left",
        Button::Right => b"right",
        Button::L2 => b"l2",
        Button::R2 => b"r2",
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn near(a: f32, b: f32) -> bool {
        (a - b).abs() < 1.0e-4
    }

    #[test]
    fn the_theme_chooses_the_list_before_the_grid() {
        assert_eq!(system_layout(false, false), SystemLayout::Carousel);
        assert_eq!(system_layout(true, false), SystemLayout::TextList);
        assert_eq!(system_layout(false, true), SystemLayout::ImageGrid);
        assert_eq!(system_layout(true, true), SystemLayout::TextList);
    }

    #[test]
    fn the_view_overrides_the_transition_of_the_carousel() {
        let base = |kind: &[u8]| {
            let (kind, transition) =
                system_transition(kind, 350.0, false, false, b"slide", 900.0, b"vertical");
            (kind.to_vec(), transition)
        };
        let default = base(b"fade");
        assert_eq!(default.0, b"fade");
        assert_eq!(
            default.1,
            SystemTransition {
                speed: 350.0,
                horizontal: false
            }
        );

        let same = system_transition(b"fade", 350.0, false, true, b"", -1.0, b"");
        assert_eq!(
            same,
            (
                &b"fade"[..],
                SystemTransition {
                    speed: 350.0,
                    horizontal: false
                }
            )
        );
        let override_all =
            system_transition(b"fade", 350.0, true, true, b"slide", 0.0, b"vertical");
        assert_eq!(
            override_all,
            (
                &b"slide"[..],
                SystemTransition {
                    speed: 0.0,
                    horizontal: false
                }
            )
        );
        let horizontal =
            system_transition(b"fade", 350.0, false, true, b"fade", 500.0, b"horizontal");
        assert!(horizontal.1.horizontal);
    }

    #[test]
    fn static_backgrounds_are_named_after_their_prefix() {
        assert!(is_static_background(b"staticBackground"));
        assert!(is_static_background(b"staticBackground1"));
        assert!(!is_static_background(b"background"));
        assert!(!is_static_background(b""));
    }

    #[test]
    fn extras_choose_their_playlist_from_their_path() {
        assert_eq!(video_playlist(b"{random:video}"), ExtraPlaylist::Random);
        assert_eq!(video_playlist(b"{random"), ExtraPlaylist::Random);
        assert_eq!(video_playlist(b"/videos/intro.M3U"), ExtraPlaylist::M3u);
        assert_eq!(video_playlist(b"/videos/intro.m3u"), ExtraPlaylist::M3u);
        assert_eq!(video_playlist(b"/videos/intro.mp4"), ExtraPlaylist::None);
        assert_eq!(video_playlist(b""), ExtraPlaylist::None);

        assert_eq!(random_image(b"{random"), RandomImage::Image);
        assert_eq!(random_image(b"{random:thumbnail}"), RandomImage::Thumbnail);
        assert_eq!(random_image(b"{random:marquee}"), RandomImage::Marquee);
        assert_eq!(random_image(b"{random:fanart}"), RandomImage::Fanart);
        assert_eq!(random_image(b"{random:titleshot}"), RandomImage::Titleshot);
        assert_eq!(random_image(b"{random:other}"), RandomImage::Image);
        assert_eq!(random_image(b"folder/image.png"), RandomImage::None);
    }

    #[test]
    fn the_help_bar_follows_netplay_and_the_all_system() {
        let plan = |netplay, all, manufacturer, groups, full| {
            system_help_plan(netplay, all, manufacturer, groups, full)
        };
        assert_eq!(
            plan(true, false, true, false, true),
            SystemHelpPlan {
                x_netplay: true,
                y_quick_search: true,
                y_random: false,
                navigation_bar: true,
                files: true
            }
        );
        assert_eq!(
            plan(false, true, false, true, false),
            SystemHelpPlan {
                x_netplay: false,
                y_quick_search: true,
                y_random: false,
                navigation_bar: false,
                files: false
            }
        );
        assert_eq!(
            plan(false, false, true, true, false),
            SystemHelpPlan {
                x_netplay: false,
                y_quick_search: false,
                y_random: true,
                navigation_bar: false,
                files: false
            }
        );
    }

    #[test]
    fn the_default_elements_are_placed_on_the_screen() {
        let metrics = system_layout_metrics([1280.0, 720.0], 20.0);
        assert!(near(metrics.carousel_width, 1280.0));
        assert!(near(metrics.carousel_height, 0.2325 * 720.0));
        assert!(near(metrics.carousel_y, 0.5 * (720.0 - 0.2325 * 720.0)));
        assert!(near(metrics.info_width, 1280.0));
        assert!(near(metrics.info_height, 44.0));
        assert!(near(
            metrics.info_y,
            metrics.carousel_y + metrics.carousel_height - 0.2
        ));
        assert!(near(metrics.carousel_x, 0.0));
        assert!(near(metrics.info_x, 0.0));
    }

    #[test]
    fn the_navigation_bar_keeps_its_width_on_the_screen() {
        assert_eq!(navigation_bar_width(1920.0, 20.0), 640.0);
        assert_eq!(navigation_bar_width(1920.0, 50.0), 960.0);
        assert_eq!(navigation_bar_width(1000.0, 10.0), 1000.0 / 3.0);
    }

    #[test]
    fn the_cursor_has_to_be_an_entry() {
        assert_eq!(active_entry(-1, 4), -1);
        assert_eq!(active_entry(0, 4), 0);
        assert_eq!(active_entry(3, 4), 3);
        assert_eq!(active_entry(4, 4), -1);
        assert_eq!(active_entry(0, 0), -1);
    }

    #[test]
    fn extras_are_shown_only_when_the_view_is() {
        assert!(activate_extras(true, true, false, false));
        assert!(!activate_extras(false, true, false, false));
        assert!(!activate_extras(true, false, false, false));
        assert!(!activate_extras(true, true, true, false));
        assert!(!activate_extras(true, true, false, true));
    }

    #[test]
    fn backgrounds_and_walls_are_found() {
        assert!(is_background_extra(b"background"));
        assert!(is_background_extra(b"bg-nes"));
        assert!(is_background_extra(b"bg_nes"));
        assert!(!is_background_extra(b"bg"));
        assert!(!is_background_extra(b"Bg-nes"));
        assert!(!is_background_extra(b""));

        let screen = [1280.0, 720.0];
        assert!(is_wall_extra(true, [0.0, 0.0, 0.0], screen, screen));
        assert!(!is_wall_extra(false, [0.0, 0.0, 0.0], screen, screen));
        assert!(!is_wall_extra(true, [1.0, 0.0, 0.0], screen, screen));
        assert!(!is_wall_extra(true, [0.0, 0.0, 1.0], screen, screen));
        assert!(!is_wall_extra(
            true,
            [0.0, 0.0, 0.0],
            [1280.0, 719.0],
            screen
        ));
    }

    #[test]
    fn storyboards_have_their_theme_names() {
        assert_eq!(story_name(Story::Activate), b"activate");
        assert_eq!(story_name(Story::ActivateNext), b"activateNext");
        assert_eq!(story_name(Story::ActivatePrevious), b"activatePrev");
        assert_eq!(story_name(Story::Deactivate), b"deactivate");
        assert_eq!(story_name(Story::DeactivateNext), b"deactivateNext");
        assert_eq!(story_name(Story::DeactivatePrevious), b"deactivatePrev");
        assert_eq!(story_name(Story::Open), b"open");
        assert_eq!(story_name(Story::Unnamed), b"");
        assert_eq!(story_name(Story::None), b"");
        assert_eq!(
            RUNNING_STORIES,
            [
                &b"activate"[..],
                &b"activateNext"[..],
                &b"activatePrev"[..],
                &b"deactivate"[..],
                &b"deactivateNext"[..],
                &b"deactivatePrev"[..]
            ]
        );
    }

    #[test]
    fn a_collection_finds_its_folder_in_the_bundle() {
        let children = [
            (&b"nes"[..], false),
            (&b"favorites"[..], false),
            (&b"favorites"[..], true),
            (&b"favorites"[..], true),
            (&b"all"[..], true),
        ];
        let list: Vec<(&[u8], bool)> = children.to_vec();
        assert_eq!(collection_child(b"favorites", list.clone()), Some(2));
        assert_eq!(collection_child(b"all", list.clone()), Some(4));
        assert_eq!(collection_child(b"missing", list.clone()), None);
        assert_eq!(
            collection_child(b"favorites", list.into_iter().take(2)),
            None
        );
    }

    #[test]
    fn turning_lists_places_the_current_one() {
        assert_eq!(placed_index(1, 1, 5), 2);
        assert_eq!(placed_index(0, 2, 5), 2);
        assert_eq!(placed_index(4, -2, 5), 2);
        assert_eq!(placed_index(0, 0, 5), 0);
        assert_eq!(placed_index(3, 5, 0), 0);
    }

    #[test]
    fn fade_transitions_are_immediate_and_fades_have_a_color() {
        assert!(immediate_transition(true, b"slide"));
        assert!(immediate_transition(false, b"fade"));
        assert!(!immediate_transition(false, b"slide"));
        assert!(!immediate_transition(false, b""));
        assert_eq!(fade_color(0.0), 0);
        assert_eq!(fade_color(0.5), 127);
        assert_eq!(fade_color(1.0), 255);
    }

    #[test]
    fn the_first_missing_bios_system_is_checked() {
        let system = |name: &str, statuses: &[&str]| BiosSystem {
            name: name.as_bytes().to_vec(),
            statuses: statuses
                .iter()
                .map(|status| status.as_bytes().to_vec())
                .collect(),
        };
        let systems = [
            system("snes", &["OK", "MISSING"]),
            system("nes", &["OK"]),
            system("snes", &["OK"]),
        ];
        assert!(missing_bios(b"nes", &[system("nes", &["MISSING"])]));
        assert!(missing_bios(b"snes", &systems));
        assert!(!missing_bios(b"nes", &systems));
        assert!(!missing_bios(b"gba", &systems));
        assert!(!missing_bios(b"empty", &[system("empty", &[])]));
        assert!(!missing_bios(b"any", &[]));
    }

    #[test]
    fn a_launch_of_windows_installers_keeps_the_view() {
        assert!(launch_reports_success(b"windows_installers"));
        assert!(!launch_reports_success(b"snes"));
        assert!(!launch_reports_success(b""));
    }

    #[test]
    fn a_changed_file_repopulates_its_parent_or_the_root() {
        assert_eq!(changed_list(false), ChangedList::Parent);
        assert_eq!(changed_list(true), ChangedList::RootAndClearStack);
    }

    #[test]
    fn the_parent_folder_is_shown_inside_a_folder() {
        assert!(shows_parent_folder(true, true));
        assert!(!shows_parent_folder(false, true));
        assert!(!shows_parent_folder(true, false));
        assert!(!shows_parent_folder(false, false));
    }

    #[test]
    fn entering_a_folder_and_going_back() {
        assert!(can_enter_folder(true, 1));
        assert!(!can_enter_folder(true, 0));
        assert!(!can_enter_folder(false, 3));

        assert_eq!(back_action(2, true), BackAction::PopStack);
        assert_eq!(back_action(0, true), BackAction::ClosePopup);
        assert_eq!(back_action(0, false), BackAction::Leave);

        assert_eq!(back_folder(true, true), BackFolder::Parent);
        assert_eq!(back_folder(false, true), BackFolder::GroupRoot);
        assert_eq!(back_folder(false, false), BackFolder::None);

        assert!(repopulate_uses_top(1, true));
        assert!(!repopulate_uses_top(1, false));
        assert!(!repopulate_uses_top(0, true));

        assert_eq!(leave_target(true, true), LeaveTarget::GroupParent);
        assert_eq!(leave_target(false, true), LeaveTarget::CollectionView);
        assert_eq!(leave_target(false, false), LeaveTarget::SelfSystem);

        assert!(header_uses_stack(true, false, false));
        assert!(header_uses_stack(true, true, true));
        assert!(!header_uses_stack(true, true, false));
        assert!(!header_uses_stack(false, false, false));
    }

    #[test]
    fn favorites_and_random_entries() {
        assert_eq!(favorites_filter(false), FilterOperation::Set);
        assert_eq!(favorites_filter(true), FilterOperation::Clear);

        assert_eq!(random_index(3, 0), 0);
        assert_eq!(random_index(3, 2), 2);
        assert_eq!(random_index(3, 3), -1);
        assert_eq!(random_index(3, -1), -1);
        assert_eq!(random_index(0, 0), -1);
    }

    #[test]
    fn letters_keep_only_the_games() {
        let entries = [
            (&b"zelda"[..], true),
            (&b"folder"[..], false),
            (&b"Aladdin"[..], true),
            (&b"1942"[..], true),
            (&b"placeholder"[..], false),
        ];
        let letters = letters_of_games(&entries);
        let letters: Vec<&[u8]> = letters.iter().map(Vec::as_slice).collect();
        assert_eq!(letters, [&b"1"[..], &b"A"[..], &b"Z"[..]]);
        assert!(letters_of_games(&[(&b"folder"[..], false)]).is_empty());
    }

    #[test]
    fn the_parent_folder_takes_the_name_above_it() {
        let (choice, dest) = parent_folder_choice(0, b"second", b"snes");
        assert_eq!(
            choice,
            ParentFolderChoice {
                copies_media: false,
                uses_system_logo: true
            }
        );
        assert_eq!(dest, b"snes");

        let (choice, dest) = parent_folder_choice(1, b"second", b"snes");
        assert!(!choice.copies_media && choice.uses_system_logo);
        assert_eq!(dest, b"snes");

        let (choice, dest) = parent_folder_choice(2, b"second", b"snes");
        assert_eq!(
            choice,
            ParentFolderChoice {
                copies_media: true,
                uses_system_logo: false
            }
        );
        assert_eq!(dest, b"second");

        let (choice, dest) = parent_folder_choice(3, b"third", b"snes");
        assert!(choice.copies_media && !choice.uses_system_logo);
        assert_eq!(dest, b"third");
    }

    #[test]
    fn placeholder_texts_keep_their_punctuation() {
        assert_eq!(named_template(b"Back to %s", b"snes"), b"Back to snes");
        assert_eq!(named_template(b"%s%% %s", b"100"), b"100% 100");
        assert_eq!(named_template(b"no name", b"snes"), b"no name");
        assert_eq!(bracketed(b"No Entries Found"), b"<No Entries Found>");
        assert_eq!(
            prefix_space(b"Games similar to", b"Zelda"),
            b"Games similar to Zelda"
        );
        assert_eq!(prefix_space(b"", b"x"), b" x");
    }

    #[test]
    fn the_first_existing_extra_stops_the_search() {
        let paths: [&[u8]; 3] = [b"/a", b"/b", b"/c"];
        let mut asked = 0;
        let found = first_existing(&paths, |path| {
            asked += 1;
            path == b"/b"
        });
        assert_eq!((found, asked), (Some(1), 2));
        assert_eq!(first_existing(&paths, |_| false), None);
        assert_eq!(first_existing(&[], |_| panic!("not called")), None);
    }

    #[test]
    fn themed_images_need_a_visible_element_or_force() {
        assert!(themed_image_should_load(true, false, 0, false, false));
        assert!(themed_image_should_load(false, true, 1, false, false));
        assert!(themed_image_should_load(false, true, 1, true, true));
        assert!(!themed_image_should_load(false, true, 1, true, false));
        assert!(!themed_image_should_load(false, true, 0, false, true));
        assert!(!themed_image_should_load(false, false, 5, false, true));
    }

    #[test]
    fn the_lists_fill_the_screen_below_the_header() {
        let basic = basic_list_layout([1000.0, 600.0]);
        assert_eq!(
            basic,
            LayoutRect {
                x: 0.0,
                y: 120.0,
                width: 1000.0,
                height: 480.0
            }
        );
        let split = split_list_layout(1000.0);
        assert!(near(split.x, 1000.0 * (0.50 + 0.01)));
        assert!(near(split.width, 1000.0 * (0.50 - 0.01)));
    }

    #[test]
    fn the_details_place_their_media_and_description() {
        let image = detail_image_layout([1000.0, 600.0], 30.0);
        assert!(near(image.x, 250.0));
        assert!(near(image.y, 30.0 + 127.5));
        assert!(near(image.width, 1000.0 * (0.50 - 0.02)));
        assert!(near(image.height, 240.0));

        let video = detail_video_layout([1000.0, 600.0]);
        assert!(near(video.x, 250.0));
        assert!(near(video.y, 240.0));
        assert!(near(video.width, 1000.0 * (0.5 - 0.02)));
        assert!(near(video.height, 240.0));

        let description = description_layout([1000.0, 600.0]);
        assert!(near(description.x, 10.0));
        assert!(near(description.y, 390.0));
        assert!(near(description.width, 480.0));
        assert!(near(description.height, 210.0));
        assert!(near(description_y_after_metadata(250.0, 600.0), 256.0));
    }

    #[test]
    fn flags_and_folders_have_their_icons() {
        assert_eq!(flag_image(b"fr", true), b":/flags/fr.png");
        assert_eq!(flag_image(b"", true), b":/flags/.png");
        assert_eq!(flag_image(b"fr", false), b":/folder.svg");
    }

    #[test]
    fn the_details_load_extras_and_fade() {
        assert!(loads_themed_extras(true, false, false, false));
        assert!(!loads_themed_extras(false, false, false, false));
        assert!(!loads_themed_extras(true, true, false, false));
        assert!(!loads_themed_extras(true, false, true, false));
        assert!(!loads_themed_extras(true, false, false, true));

        assert_eq!(fade_full_opacity(true, 10), 255);
        assert_eq!(fade_full_opacity(false, 10), 10);
        assert_eq!(fade_full_opacity(false, 255), 255);
    }

    #[test]
    fn quick_buttons_have_their_input_names() {
        assert_eq!(quick_button_name(Button::Left), b"left");
        assert_eq!(quick_button_name(Button::Right), b"right");
        assert_eq!(quick_button_name(Button::L2), b"l2");
        assert_eq!(quick_button_name(Button::R2), b"r2");
    }
}
