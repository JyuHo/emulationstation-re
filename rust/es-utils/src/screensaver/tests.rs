//! Unit tests of the screensaver with a simulated host: media selection, states, fades, labels,
//! decorations and the render plans.

use super::view::{GameSaver, Screen};
use super::{
    DecorationSet, Host, LaunchDecision, Level, MediaKind, RenderKind, ScreenSaver, State,
    SystemInfo, Viewing, FADE_TIME, STATIC_SCREENSAVER_POLL_INTERVAL,
};
use crate::screensaver::view::Rect;
use std::cell::RefCell;
use std::collections::{HashMap, HashSet, VecDeque};

type EventLog = Vec<(Vec<u8>, Vec<Vec<u8>>)>;

#[derive(Clone, Default)]
struct FakeGame {
    video: Vec<u8>,
    image: Vec<u8>,
    marquee: Vec<u8>,
    path: Vec<u8>,
    name: Vec<u8>,
    system: Vec<u8>,
    full_system: Vec<u8>,
    source_system: Vec<u8>,
    source_full_system: Vec<u8>,
    remote: bool,
}

struct FakeHost {
    strings: RefCell<HashMap<Vec<u8>, Vec<u8>>>,
    bools: RefCell<HashMap<Vec<u8>, bool>>,
    ints: RefCell<HashMap<Vec<u8>, i32>>,
    conf: RefCell<HashMap<Vec<u8>, Vec<u8>>>,
    random: RefCell<VecDeque<i32>>,
    random_calls: RefCell<Vec<i32>>,
    logs: RefCell<Vec<(Level, Vec<u8>)>>,
    events: RefCell<EventLog>,
    now: RefCell<i64>,
    format_calls: RefCell<Vec<(i64, Vec<u8>)>>,
    language: RefCell<Vec<u8>>,
    files: RefCell<HashSet<Vec<u8>>>,
    regular: RefCell<HashSet<Vec<u8>>>,
    directories: RefCell<HashSet<Vec<u8>>>,
    dirs: RefCell<HashMap<Vec<u8>, Vec<Vec<u8>>>>,
    dir_calls: RefCell<Vec<(Vec<u8>, bool)>>,
    texts: RefCell<HashMap<Vec<u8>, Vec<u8>>>,
    screenshot: RefCell<Vec<u8>>,
    font_path: RefCell<Vec<u8>>,
    letter_base: f32,
    letter_scale: f32,
    systems: RefCell<Vec<SystemInfo>>,
    system_games: RefCell<HashMap<usize, Vec<usize>>>,
    games: RefCell<HashMap<usize, FakeGame>>,
    decorations: RefCell<HashMap<usize, Vec<DecorationSet>>>,
    system_reads: RefCell<usize>,
    viewing: RefCell<Viewing>,
    cursor: RefCell<Option<usize>>,
    selected_system: RefCell<Vec<u8>>,
    suspend_supported: RefCell<bool>,
    suspended: RefCell<bool>,
    power_mode: RefCell<i32>,
    power_runs: RefCell<Vec<bool>>,
    audio: RefCell<Vec<&'static str>>,
}

impl Default for FakeHost {
    fn default() -> Self {
        Self {
            strings: RefCell::new(HashMap::new()),
            bools: RefCell::new(HashMap::new()),
            ints: RefCell::new(HashMap::new()),
            conf: RefCell::new(HashMap::new()),
            random: RefCell::new(VecDeque::new()),
            random_calls: RefCell::new(Vec::new()),
            logs: RefCell::new(Vec::new()),
            events: RefCell::new(Vec::new()),
            now: RefCell::new(0),
            format_calls: RefCell::new(Vec::new()),
            language: RefCell::new(b"en_US".to_vec()),
            files: RefCell::new(HashSet::new()),
            regular: RefCell::new(HashSet::new()),
            directories: RefCell::new(HashSet::new()),
            dirs: RefCell::new(HashMap::new()),
            dir_calls: RefCell::new(Vec::new()),
            texts: RefCell::new(HashMap::new()),
            screenshot: RefCell::new(b"/shots".to_vec()),
            font_path: RefCell::new(b"/font.ttf".to_vec()),
            letter_base: 2.4,
            letter_scale: 0.75,
            systems: RefCell::new(Vec::new()),
            system_games: RefCell::new(HashMap::new()),
            games: RefCell::new(HashMap::new()),
            decorations: RefCell::new(HashMap::new()),
            system_reads: RefCell::new(0),
            viewing: RefCell::new(Viewing::Other),
            cursor: RefCell::new(None),
            selected_system: RefCell::new(b"nes".to_vec()),
            suspend_supported: RefCell::new(false),
            suspended: RefCell::new(false),
            power_mode: RefCell::new(10_000),
            power_runs: RefCell::new(Vec::new()),
            audio: RefCell::new(Vec::new()),
        }
    }
}

impl FakeHost {
    fn set_string(&self, key: &[u8], value: &[u8]) {
        self.strings
            .borrow_mut()
            .insert(key.to_vec(), value.to_vec());
    }
    fn set_bool(&self, key: &[u8], value: bool) {
        self.bools.borrow_mut().insert(key.to_vec(), value);
    }
    fn set_int(&self, key: &[u8], value: i32) {
        self.ints.borrow_mut().insert(key.to_vec(), value);
    }
    fn exists(&self, path: &[u8]) {
        self.files.borrow_mut().insert(path.to_vec());
        self.regular.borrow_mut().insert(path.to_vec());
    }
    fn add_game(&self, id: usize, game: FakeGame) {
        self.games.borrow_mut().insert(id, game);
    }
    fn logs(&self) -> Vec<(Level, Vec<u8>)> {
        self.logs.borrow().clone()
    }
    fn events(&self) -> Vec<(Vec<u8>, Vec<Vec<u8>>)> {
        self.events.borrow().clone()
    }
    fn formats(&self) -> Vec<(i64, Vec<u8>)> {
        self.format_calls.borrow().clone()
    }
}

impl Host for FakeHost {
    fn setting_string(&self, name: &[u8]) -> Vec<u8> {
        self.strings.borrow().get(name).cloned().unwrap_or_default()
    }
    fn setting_bool(&self, name: &[u8]) -> bool {
        *self.bools.borrow().get(name).unwrap_or(&false)
    }
    fn setting_int(&self, name: &[u8]) -> i32 {
        *self.ints.borrow().get(name).unwrap_or(&0)
    }
    fn system_conf(&self, name: &[u8]) -> Vec<u8> {
        self.conf.borrow().get(name).cloned().unwrap_or_default()
    }
    fn random(&self, max: i32) -> i32 {
        self.random_calls.borrow_mut().push(max);
        if max <= 1 {
            return 0;
        }
        let value = self.random.borrow_mut().pop_front().unwrap_or(0);
        assert!(
            (0..max).contains(&value),
            "test script gave {value} for max {max}"
        );
        value
    }
    fn log(&self, level: Level, text: &[u8]) {
        self.logs.borrow_mut().push((level, text.to_vec()));
    }
    fn now(&self) -> i64 {
        *self.now.borrow()
    }
    fn format_time(&self, timestamp: i64, format: &[u8]) -> Vec<u8> {
        self.format_calls
            .borrow_mut()
            .push((timestamp, format.to_vec()));
        let mut out = format.to_vec();
        out.extend_from_slice(format!("@{timestamp}").as_bytes());
        out
    }
    fn language(&self) -> Vec<u8> {
        self.language.borrow().clone()
    }
    fn exists(&self, path: &[u8]) -> bool {
        self.files.borrow().contains(path)
            || self.directories.borrow().contains(path)
            || self.texts.borrow().contains_key(path)
    }
    fn is_directory(&self, path: &[u8]) -> bool {
        self.directories.borrow().contains(path)
    }
    fn is_regular_file(&self, path: &[u8]) -> bool {
        self.regular.borrow().contains(path)
    }
    fn dir_content(&self, dir: &[u8], recursive: bool) -> Vec<Vec<u8>> {
        self.dir_calls.borrow_mut().push((dir.to_vec(), recursive));
        self.dirs.borrow().get(dir).cloned().unwrap_or_default()
    }
    fn read_text(&self, path: &[u8]) -> Vec<u8> {
        self.texts.borrow().get(path).cloned().unwrap_or_default()
    }
    fn screenshot_path(&self) -> Vec<u8> {
        self.screenshot.borrow().clone()
    }
    fn menu_font_path(&self) -> Vec<u8> {
        self.font_path.borrow().clone()
    }
    fn letter_height(&self, size: i32, _: &[u8]) -> f32 {
        size as f32 * self.letter_scale + self.letter_base
    }
    fn systems(&self) -> Vec<SystemInfo> {
        *self.system_reads.borrow_mut() += 1;
        self.systems.borrow().clone()
    }
    fn files_recursive(&self, system: usize) -> Vec<usize> {
        self.system_games
            .borrow()
            .get(&system)
            .cloned()
            .unwrap_or_default()
    }
    fn game_video_path(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.video.clone())
            .unwrap_or_default()
    }
    fn game_image_path(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.image.clone())
            .unwrap_or_default()
    }
    fn game_marquee_path(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.marquee.clone())
            .unwrap_or_default()
    }
    fn game_path(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.path.clone())
            .unwrap_or_default()
    }
    fn game_name(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.name.clone())
            .unwrap_or_default()
    }
    fn game_system_name(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.system.clone())
            .unwrap_or_default()
    }
    fn game_system_full_name(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.full_system.clone())
            .unwrap_or_default()
    }
    fn game_source_system_name(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.source_system.clone())
            .unwrap_or_default()
    }
    fn game_source_system_full_name(&self, game: usize) -> Vec<u8> {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.source_full_system.clone())
            .unwrap_or_default()
    }
    fn game_is_remote(&self, game: usize) -> bool {
        self.games
            .borrow()
            .get(&game)
            .map(|game| game.remote)
            .unwrap_or(false)
    }
    fn decoration_sets(&self, game: usize) -> Vec<DecorationSet> {
        self.decorations
            .borrow()
            .get(&game)
            .cloned()
            .unwrap_or_default()
    }
    fn fire_event(&self, name: &[u8], args: &[&[u8]]) {
        self.events
            .borrow_mut()
            .push((name.to_vec(), args.iter().map(|a| a.to_vec()).collect()));
    }
    fn viewing(&self) -> Viewing {
        *self.viewing.borrow()
    }
    fn game_list_cursor(&self) -> Option<usize> {
        *self.cursor.borrow()
    }
    fn selected_system_name(&self) -> Vec<u8> {
        self.selected_system.borrow().clone()
    }
    fn suspend_supported(&self) -> bool {
        *self.suspend_supported.borrow()
    }
    fn suspend(&self) {
        *self.suspended.borrow_mut() = true;
    }
    fn power_mode(&self) -> i32 {
        *self.power_mode.borrow()
    }
    fn power_saver_running(&self, running: bool) {
        self.power_runs.borrow_mut().push(running);
    }
    fn audio_deinit(&self) {
        self.audio.borrow_mut().push("deinit");
    }
    fn audio_init(&self) {
        self.audio.borrow_mut().push("init");
    }
    fn audio_change_playlist(&self) {
        self.audio.borrow_mut().push("playlist");
    }
    fn audio_play_random_music(&self) {
        self.audio.borrow_mut().push("random");
    }
}

fn image_game(id: usize, path: &[u8]) -> FakeGame {
    FakeGame {
        image: path.to_vec(),
        path: format!("/roms/{id}.zip").into_bytes(),
        name: format!("Game {id}").into_bytes(),
        system: format!("sys{id}").into_bytes(),
        full_system: format!("System {id}").into_bytes(),
        source_system: format!("source{id}").into_bytes(),
        source_full_system: format!("Source System {id}").into_bytes(),
        ..FakeGame::default()
    }
}

fn video_game(id: usize, path: &[u8]) -> FakeGame {
    FakeGame {
        video: path.to_vec(),
        ..image_game(id, b"")
    }
}

fn media_host() -> FakeHost {
    let host = FakeHost::default();
    host.systems.borrow_mut().extend([
        SystemInfo {
            id: 1,
            is_game_system: true,
            is_collection: false,
            has_image_viewer_platform: false,
            has_ignore_platform: false,
        },
        SystemInfo {
            id: 2,
            is_game_system: true,
            is_collection: true,
            has_image_viewer_platform: false,
            has_ignore_platform: false,
        },
        SystemInfo {
            id: 3,
            is_game_system: true,
            is_collection: false,
            has_image_viewer_platform: true,
            has_ignore_platform: false,
        },
        SystemInfo {
            id: 4,
            is_game_system: true,
            is_collection: false,
            has_image_viewer_platform: false,
            has_ignore_platform: true,
        },
        SystemInfo {
            id: 5,
            is_game_system: true,
            is_collection: false,
            has_image_viewer_platform: false,
            has_ignore_platform: false,
        },
        SystemInfo {
            id: 6,
            is_game_system: false,
            is_collection: false,
            has_image_viewer_platform: false,
            has_ignore_platform: false,
        },
    ]);
    host.add_game(1, image_game(1, b"/img/1.png"));
    host.add_game(
        2,
        FakeGame {
            video: b"/vid/2.mp4".to_vec(),
            image: b"/img/2.png".to_vec(),
            ..image_game(2, b"/img/2.png")
        },
    );
    host.add_game(
        3,
        FakeGame {
            video: b"/vid/3.mp4".to_vec(),
            ..image_game(3, b"")
        },
    );
    host.add_game(4, image_game(4, b"/img/4.png"));
    for id in [1, 2, 3] {
        host.exists(&host.game_image_path(id));
        host.exists(&host.game_video_path(id));
    }
    // 3 has a path, but its video file is missing.
    host.regular.borrow_mut().remove(b"/vid/3.mp4".as_slice());
    host.files.borrow_mut().remove(b"/vid/3.mp4".as_slice());
    host.exists(b"/img/4.png");
    host.system_games.borrow_mut().insert(1, vec![1, 2, 1]);
    host.system_games.borrow_mut().insert(2, vec![1, 4]);
    host.system_games.borrow_mut().insert(3, vec![4]);
    host.system_games.borrow_mut().insert(4, vec![4]);
    host.system_games.borrow_mut().insert(5, vec![2, 3, 4]);
    host.system_games.borrow_mut().insert(6, vec![4]);
    host
}

#[test]
fn media_lists_filter_systems_dedup_and_use_the_cache() {
    let host = media_host();
    let mut saver = ScreenSaver::new();
    // 2 is a collection, 3 an image viewer, 4 ignored, 6 not a game system; 1 and 5 remain.
    // 4 in system 1 is missing in system_games, g2 appears in systems 1 and 5.
    assert_eq!(saver.count_game_list_nodes(&host, false), 3);
    assert_eq!(saver.media_count(false), 3);
    assert!(saver.media_loaded(false));
    assert!(!saver.media_loaded(true));
    // The cached list does not ask the systems again.
    let reads = *host.system_reads.borrow();
    assert_eq!(saver.count_game_list_nodes(&host, false), 3);
    assert_eq!(*host.system_reads.borrow(), reads);

    assert_eq!(saver.count_game_list_nodes(&host, true), 2);
    assert_eq!(saver.media_count(true), 2);
    saver.reset_counts();
    assert!(!saver.media_loaded(false) && !saver.media_loaded(true));
    assert_eq!(saver.media_count(false), 0);
}

#[test]
fn picking_images_removes_them_and_resets_the_list_when_empty() {
    let host = media_host();
    let mut saver = ScreenSaver::new();
    // The image list is [1, 2, 4]: pick index 1 -> game 2.
    host.random.borrow_mut().extend([1]);
    let path = saver.pick_random_game_media(&host, false);
    assert_eq!(path, b"/img/2.png");
    assert_eq!(saver.current_game(), Some(2));
    assert_eq!(saver.game_name(), b"source2");
    assert_eq!(saver.system_name(), b"Source System 2");
    assert_eq!(saver.media_count(false), 2);

    // The list is [1, 4]: pick index 0 -> game 1, selected by game-added.
    host.random.borrow_mut().push_back(0);
    assert_eq!(saver.pick_random_game_media(&host, false), b"/img/1.png");
    assert_eq!(saver.current_game(), Some(1));

    // The list is [4]: random(1) does not consume a value; the list empties and resets.
    assert_eq!(saver.pick_random_game_media(&host, false), b"/img/4.png");
    assert_eq!(saver.media_count(false), 0);
    assert!(!saver.media_loaded(false));
    assert!(host.logs().iter().any(|(level, text)| {
        *level == Level::Debug
            && text == b"ImageScreenSaver::pickRandomGameMedia - All images used, resetting list."
    }));
    // Rebuilding finds the three games again.
    assert_eq!(saver.count_game_list_nodes(&host, false), 3);
    assert!(saver.media_loaded(false));
}

#[test]
fn picking_videos_skips_missing_files_and_never_divides_by_zero() {
    let host = media_host();
    let mut saver = ScreenSaver::new();
    // Video list is [2, 3]; 3 has a path but no file. Index 1 picks 3, fails, then 2.
    host.random.borrow_mut().push_back(1);
    assert_eq!(saver.pick_random_game_media(&host, true), b"/vid/2.mp4");
    assert_eq!(saver.current_game(), Some(2));
    assert_eq!(saver.media_count(true), 0);
    assert!(!saver.media_loaded(true));
    assert!(host.logs().iter().any(|(_, text)| {
        text == b"VideoScreenSaver::pickRandomGameMedia - All videos used, resetting list."
    }));

    // Only missing videos remain: the old code divided by zero after erasing the last one.
    host.regular.borrow_mut().remove(b"/vid/2.mp4".as_slice());
    host.files.borrow_mut().remove(b"/vid/2.mp4".as_slice());
    host.random.borrow_mut().push_back(0);
    assert!(saver.pick_random_game_media(&host, true).is_empty());
    assert_eq!(saver.current_game(), None);
    assert_eq!(saver.media_count(true), 0);
    assert!(saver.media_loaded(true));
    assert_eq!(saver.game_name(), b"source2", "names keep the old value");
    assert_eq!(saver.system_name(), b"Source System 2");

    // No game at all.
    let empty = FakeHost::default();
    assert!(saver.pick_random_game_media(&empty, false).is_empty());
    assert!(saver.pick_random_game_media(&empty, true).is_empty());
}

#[test]
fn custom_folder_filters_files_by_extension_and_logs_empty_cases() {
    let host = FakeHost::default();
    host.set_bool(b"SlideshowScreenSaverRecurse", true);
    host.set_string(b"SlideshowScreenSaverImageFilter", b".png,.jpg");
    host.directories.borrow_mut().insert(b"/shots".to_vec());
    host.dirs.borrow_mut().insert(
        b"/shots".to_vec(),
        vec![
            b"/shots/a.png".to_vec(),
            b"/shots/b.jpg".to_vec(),
            b"/shots/c.txt".to_vec(),
            b"/shots/noext".to_vec(),
            b"/shots/sub".to_vec(),
            b"/shots/ghost.png".to_vec(),
        ],
    );
    for file in [
        b"/shots/a.png".as_slice(),
        b"/shots/b.jpg",
        b"/shots/c.txt",
        b"/shots/noext",
    ] {
        host.exists(file);
    }
    host.directories.borrow_mut().insert(b"/shots/sub".to_vec());
    // ".png, .jpg, and a name without extension match the old filter; .txt and a folder do not."
    host.random.borrow_mut().push_back(2);
    let mut saver = ScreenSaver::new();
    assert_eq!(
        saver.pick_random_custom_image(&host, false),
        b"/shots/noext"
    );
    assert_eq!(
        host.dir_calls.borrow().as_slice(),
        [(b"/shots".to_vec(), true)]
    );

    // The video settings have their own keys; a dot in a folder name still counts as an extension.
    host.set_string(b"SlideshowScreenSaverVideoDir", b"/vids");
    host.set_string(b"SlideshowScreenSaverVideoFilter", b".mp4");
    host.set_bool(b"SlideshowScreenSaverVideoRecurse", false);
    host.directories.borrow_mut().insert(b"/vids".to_vec());
    host.dirs.borrow_mut().insert(
        b"/vids".to_vec(),
        vec![b"/vids.folder/clip".to_vec(), b"/vids/clip.mp4".to_vec()],
    );
    host.exists(b"/vids.folder/clip");
    host.exists(b"/vids/clip.mp4");
    host.random.borrow_mut().push_back(0);
    assert_eq!(
        saver.pick_random_custom_image(&host, true),
        b"/vids/clip.mp4"
    );
    assert_eq!(
        host.dir_calls.borrow().last(),
        Some(&(b"/vids".to_vec(), false))
    );

    // An empty folder: error and no path.
    host.dirs.borrow_mut().insert(b"/vids".to_vec(), vec![]);
    assert!(saver.pick_random_custom_image(&host, true).is_empty());
    assert!(host
        .logs()
        .iter()
        .any(|(level, text)| *level == Level::Error
            && text == b"Slideshow Screensaver - No image files found\n"));

    // A missing folder: the screenshot folder is used when the setting is empty.
    let missing = FakeHost::default();
    missing.screenshot.borrow_mut().clear();
    missing
        .screenshot
        .borrow_mut()
        .extend_from_slice(b"/missing/shots");
    assert!(saver.pick_random_custom_image(&missing, false).is_empty());
    assert!(missing.logs().iter().any(|(level, text)| {
        *level == Level::Error
            && text == b"Slideshow Screensaver - Image directory does not exist: /missing/shots\n"
    }));
}

fn slideshow_host() -> FakeHost {
    let host = FakeHost::default();
    host.set_string(b"ScreenSaverBehavior", b"slideshow");
    host.set_bool(b"StopMusicOnScreenSaver", true);
    host.set_bool(b"audio.bgmusic", true);
    host.set_bool(b"ScreenSaverDateTime", true);
    host.set_int(b"ScreenSaverSwapImageTimeout", 500);
    host.set_bool(b"SlideshowScreenSaverGameName", true);
    host.set_string(b"ScreenSaverDecorations", b"none");
    host.add_game(1, image_game(1, b"/img/1.png"));
    host.exists(b"/img/1.png");
    host.system_games.borrow_mut().insert(1, vec![1]);
    host.systems.borrow_mut().push(SystemInfo {
        id: 1,
        is_game_system: true,
        is_collection: false,
        has_image_viewer_platform: false,
        has_ignore_platform: false,
    });
    host
}

#[test]
fn slideshow_start_fades_and_swaps_with_events_audio_and_power() {
    let host = slideshow_host();
    let mut saver = ScreenSaver::new();
    let start = saver.start(&host);
    assert_eq!(start.media, MediaKind::Image);
    assert_eq!(start.path, b"/img/1.png");
    assert!(!start.fading_from_image);
    assert!(!start.cancel_screen_saver);
    // Fade out window is skipped at once and the fade in starts at full black opacity.
    assert_eq!(saver.state(), State::FadeInVideo);
    assert_eq!(saver.opacity(), 1.0);
    assert_eq!(saver.timer(), 0);
    assert_eq!(saver.video_change_time(), 500);
    assert!(saver.has_image() && !saver.has_video());
    assert_eq!(saver.current_game(), Some(1));
    assert_eq!(
        host.events(),
        vec![
            (b"screensaver-start".to_vec(), vec![b"slideshow".to_vec()]),
            (
                b"game-selected".to_vec(),
                vec![
                    b"sys1".to_vec(),
                    b"/roms/1.zip".to_vec(),
                    b"Game 1".to_vec()
                ]
            ),
        ]
    );
    assert_eq!(
        host.audio.borrow().as_slice(),
        &["init", "random", "deinit"]
    );
    assert_eq!(host.power_runs.borrow().as_slice(), &[false, true]);
    assert_eq!(
        host.logs(),
        vec![
            (
                Level::Debug,
                b"ImageScreenSaver::pickRandomGameMedia - All images used, resetting list."
                    .to_vec()
            ),
            (
                Level::Debug,
                b"ImageScreenSaver::startScreenSaver /img/1.png (remaining: 1)".to_vec()
            )
        ]
    );
    assert_eq!(saver.next_update_timeout(&host), 0, "a fade needs frames");
    assert!(!saver.allow_sleep());

    // The render only draws the new image when the state allows it and the image is loaded.
    let plan = saver.render_plan(&host, true);
    assert_eq!(plan.kind, RenderKind::Image);
    assert!(!plan.draw_fading_image);
    assert!(plan.draw_image);
    assert_eq!(plan.image_opacity, 0, "255 - 1.0 * 255");
    assert_eq!(plan.image_rect_color, 0);
    assert!(!saver.render_plan(&host, false).draw_image);

    // The fade finishes in 500ms.
    let update = saver.update(FADE_TIME, &host);
    assert!(update.start.is_none());
    assert!(update.clear_fading);
    assert_eq!(saver.state(), State::Active);
    assert_eq!(saver.opacity(), 0.0);
    assert_eq!(saver.next_update_timeout(&host), 100, "date/time cadence");
    assert_eq!(saver.render_plan(&host, true).image_opacity, 255);
    assert_eq!(saver.render_plan(&host, true).image_rect_color, 255);

    // Part of the timer elapses.
    let update = saver.update(50, &host);
    assert!(update.start.is_none());
    assert_eq!(saver.timer(), 50);
    assert_eq!(saver.next_update_timeout(&host), 100);

    // At 500ms the slideshow moves on: the old image fades under the new one.
    host.set_bool(b"ScreenSaverDateTime", true);
    let update = saver.update(450, &host);
    assert!(update.start.is_some());
    assert!(!update.clear_fading);
    let next = update.start.unwrap();
    assert_eq!(next.media, MediaKind::Image);
    assert_eq!(next.path, b"/img/1.png");
    assert!(next.fading_from_image);
    assert_eq!(saver.state(), State::FadeInVideo);
    assert!(saver.has_fading_image());
    assert_eq!(saver.timer(), 0);
    assert!(host.logs().iter().any(|(_, text)| {
        text == b"ImageScreenSaver::pickRandomGameMedia - All images used, resetting list."
    }));
    let plan = saver.render_plan(&host, true);
    assert!(
        plan.draw_fading_image,
        "the old image stays under the new one"
    );

    // Stopping while active restores audio, updates the view and reports the cursor game.
    saver.update(500, &host);
    assert_eq!(saver.state(), State::Active);
    *host.viewing.borrow_mut() = Viewing::GameList;
    *host.cursor.borrow_mut() = Some(1);
    host.set_bool(b"ScreenSaverDateTime", false);
    let stop = saver.stop(&host);
    assert!(!stop.fading_from_image);
    assert_eq!(saver.state(), State::Inactive);
    assert!(!saver.is_active());
    assert!(saver.allow_sleep());
    assert_eq!(saver.next_update_timeout(&host), 0);
    let names: Vec<_> = host.events().into_iter().map(|(n, _)| n).collect();
    assert_eq!(
        names,
        vec![
            b"screensaver-start".to_vec(),
            b"game-selected".to_vec(),
            b"game-selected".to_vec(),
            b"screensaver-stop".to_vec(),
            b"game-selected".to_vec()
        ]
    );
    let last = host.events().pop().unwrap();
    assert_eq!(
        last,
        (
            b"game-selected".to_vec(),
            vec![
                b"source1".to_vec(),
                b"/roms/1.zip".to_vec(),
                b"Game 1".to_vec()
            ]
        )
    );
    assert_eq!(
        host.audio.borrow().as_slice(),
        &["init", "random", "deinit", "init", "playlist"]
    );
    assert_eq!(
        host.power_runs.borrow().as_slice(),
        &[false, true, false, true, false]
    );
}

#[test]
fn static_fallbacks_suspend_launch_and_timeouts() {
    // A slideshow without media falls back to an active static screen.
    let host = FakeHost::default();
    host.set_string(b"ScreenSaverBehavior", b"slideshow");
    host.set_bool(b"StopMusicOnScreenSaver", false);
    let mut saver = ScreenSaver::new();
    let start = saver.start(&host);
    assert_eq!(start.media, MediaKind::None);
    assert_eq!(saver.state(), State::Active);
    assert_eq!(saver.current_game(), None);
    assert!(saver.allow_sleep());
    assert_eq!(
        saver.next_update_timeout(&host),
        STATIC_SCREENSAVER_POLL_INTERVAL
    );
    assert_eq!(saver.render_plan(&host, false).kind, RenderKind::Static);
    assert_eq!(saver.render_plan(&host, false).static_color, 0x0000_00FF);
    host.set_string(b"ScreenSaverBehavior", b"dim");
    assert_eq!(saver.render_plan(&host, false).static_color, 0x0000_00A0);
    assert!(host.audio.borrow().is_empty(), "stop music is off");

    // Instant mode starts the media active without a fade.
    host.set_string(b"ScreenSaverBehavior", b"random video");
    host.set_int(b"ScreenSaverSwapVideoTimeout", 3000);
    host.add_game(2, video_game(2, b"/vid/2.mp4"));
    host.exists(b"/vid/2.mp4");
    host.set_bool(b"SlideshowScreenSaverCustomVideoSource", false);
    host.system_games.borrow_mut().insert(1, vec![2]);
    host.systems.borrow_mut().push(SystemInfo {
        id: 1,
        is_game_system: true,
        is_collection: false,
        has_image_viewer_platform: false,
        has_ignore_platform: false,
    });
    *host.power_mode.borrow_mut() = 200;
    let mut saver = ScreenSaver::new();
    let start = saver.start(&host);
    assert_eq!(start.media, MediaKind::Video);
    assert_eq!(saver.state(), State::Active);
    assert_eq!(saver.opacity(), 0.0);
    assert_eq!(saver.video_change_time(), 3000);
    assert_eq!(saver.next_update_timeout(&host), 0, "a video needs frames");
    let plan = saver.render_plan(&host, false);
    assert_eq!(plan.kind, RenderKind::Video);
    assert!(plan.draw_video);
    assert_eq!(plan.video_opacity, 255);
    // The timer swaps the media at 3000ms; a static behavior then keeps the old current game names.
    host.set_string(b"ScreenSaverBehavior", b"dim");
    let update = saver.update(3000, &host);
    let next = update.start.expect("timer triggers nextVideo");
    assert_eq!(next.media, MediaKind::None);
    assert!(!next.fading_from_image);
    assert_eq!(saver.state(), State::Active);
    assert_eq!(saver.current_game(), None);

    // Suspend is honored when the platform supports it; otherwise it is a black screen.
    host.set_string(b"ScreenSaverBehavior", b"suspend");
    *host.suspend_supported.borrow_mut() = true;
    let mut saver = ScreenSaver::new();
    let start = saver.start(&host);
    assert!(start.cancel_screen_saver);
    assert!(start.media == MediaKind::None);
    assert!(*host.suspended.borrow());
    assert_eq!(saver.state(), State::Inactive);
    *host.suspend_supported.borrow_mut() = false;
    let start = saver.start(&host);
    assert!(!start.cancel_screen_saver);
    assert_eq!(saver.state(), State::Active);
    assert_eq!(saver.render_plan(&host, false).static_color, 0x0000_00FF);

    // Launch decisions.
    let mut saver = ScreenSaver::new();
    assert_eq!(saver.launch_decision(&host), LaunchDecision::Nothing);
    saver.current_game = Some(2);
    host.set_bool(b"ScreenSaverControls", false);
    assert_eq!(saver.launch_decision(&host), LaunchDecision::GoToGameList);
    host.set_bool(b"ScreenSaverControls", true);
    assert_eq!(saver.launch_decision(&host), LaunchDecision::Launch);
    host.games.borrow_mut().get_mut(&2).unwrap().remote = true;
    assert_eq!(saver.launch_decision(&host), LaunchDecision::GoToGameList);
}

#[test]
fn fade_out_window_state_and_video_timer_timeouts() {
    let host = slideshow_host();
    let mut saver = ScreenSaver::new();
    saver.state = State::FadeOutWindow;
    saver.opacity = 0.25;
    let update = saver.update(250, &host);
    assert!(update.start.is_none());
    assert_eq!(saver.opacity(), 0.75);
    assert_eq!(saver.state(), State::FadeOutWindow);
    saver.update(250, &host);
    assert_eq!(saver.opacity(), 1.0);
    assert_eq!(saver.state(), State::FadeInVideo);
    assert_eq!(saver.next_update_timeout(&host), 0);

    // A slideshow timeout never goes below one and image mode respects the date cadence.
    saver.state = State::Active;
    saver.has_image = true;
    saver.timer = 600;
    saver.video_change_time = 500;
    host.set_bool(b"ScreenSaverDateTime", true);
    assert_eq!(saver.next_update_timeout(&host), 1);
    saver.timer = 0;
    host.set_int(b"ScreenSaverSwapImageTimeout", 0);
    saver.video_change_time = 0;
    assert_eq!(saver.next_update_timeout(&host), 1);
    saver.video_change_time = 500;
    assert_eq!(saver.next_update_timeout(&host), 100);
    host.set_bool(b"ScreenSaverDateTime", false);
    assert_eq!(saver.next_update_timeout(&host), 100);
    saver.video_change_time = 50;
    assert_eq!(saver.next_update_timeout(&host), 50);
    saver.has_video = true;
    assert_eq!(saver.next_update_timeout(&host), 0);
}

const SCREEN: Screen = Screen {
    width: 640,
    height: 480,
    proportion: 1.0,
    is_vertical: false,
};

fn game_host() -> FakeHost {
    let host = FakeHost::default();
    host.set_bool(b"ScreenSaverDateTime", true);
    host.set_string(b"ScreenSaverDateFormat", b"%Y-%m-%d");
    host.set_string(b"ScreenSaverTimeFormat", b"%H:%M:%S");
    host.set_bool(b"SlideshowScreenSaverGameName", true);
    host.set_bool(b"ScreenSaverMarquee", true);
    host.set_string(b"ScreenSaverDecorations", b"systems");
    host.set_string(b"ScreenSaverGameInfo", b"never");
    host.add_game(
        7,
        FakeGame {
            marquee: b"/marquee.png".to_vec(),
            path: b"/roms/7.zip".to_vec(),
            name: b"Game Seven".to_vec(),
            system: b"sys".to_vec(),
            full_system: b"The Full System".to_vec(),
            ..FakeGame::default()
        },
    );
    host.exists(b"/marquee.png");
    host.decorations.borrow_mut().insert(
        7,
        vec![
            DecorationSet {
                name: b"default_other".to_vec(),
                path: b"/decos/other".to_vec(),
                image_url: b"/decos/other/default.png".to_vec(),
            },
            DecorationSet {
                name: b"default".to_vec(),
                path: b"/decos/default".to_vec(),
                image_url: b"/decos/default/default.png".to_vec(),
            },
            DecorationSet {
                name: b"default_unglazed".to_vec(),
                path: b"/decos/unglazed".to_vec(),
                image_url: b"/decos/unglazed/default.png".to_vec(),
            },
        ],
    );
    host.exists(b"/decos/other/default.png");
    host.exists(b"/decos/default/default.png");
    host.exists(b"/decos/unglazed/default.png");
    host.directories
        .borrow_mut()
        .insert(b"/decos/other/systems".to_vec());
    host.texts.borrow_mut().insert(
        b"/decos/other/default.info".to_vec(),
        br#"{"top":10,"left":20,"bottom":30,"right":40,"width":200,"height":100}"#.to_vec(),
    );
    host
}

#[test]
fn game_labels_dates_and_constructor_layout() {
    let host = game_host();
    let mut saver = GameSaver::new(&host, SCREEN);
    let plan = saver.plan();
    assert_eq!(
        plan.viewport,
        Rect {
            x: 0,
            y: 0,
            width: 640,
            height: 480
        }
    );
    assert!(plan.date.present && plan.time.present);
    // sz = 480 / 16 = 30; margin = 15; date size = 30 * 0.66
    assert_eq!(plan.date.x, 15.0);
    assert_eq!(plan.date.y, 15.0);
    assert_eq!(plan.date.width, 640.0);
    assert_eq!(plan.date.height, (30.0f64 * 0.66) as f32);
    assert_eq!(plan.date.font_size, 19);
    assert_eq!(plan.date.color, 0xD0D0_D0FF);
    assert_eq!(plan.date.glow_color, 0x0000_0060);
    assert_eq!(plan.date.glow_size, 2);
    assert!(!plan.date.use_font_object);
    assert_eq!(plan.date.horizontal, 0);
    // The time font uses the object returned by Font::get(30) and its truncated letter height:
    // 30 * 0.75 + 2.4 = 24.9 -> 24.
    assert_eq!(plan.time.x, 15.0);
    assert_eq!(plan.time.y, 15.0 + plan.date.height * 1.3);
    assert_eq!(plan.time.width, 640.0);
    assert_eq!(plan.time.height, 24.0);
    assert_eq!(plan.time.font_size, 30);
    assert_eq!(plan.time.color, 0xFFFF_FFFF);
    assert_eq!(plan.time.glow_size, 3);
    assert!(plan.time.use_font_object);
    assert_eq!(plan.font_path, b"/font.ttf");

    // Updates only look at the clock every 100ms and only format when the second changes.
    assert_eq!(*host.now.borrow(), 0);
    *host.now.borrow_mut() = 100;
    assert!(!saver.update(99, &host).changed);
    let update = saver.update(1, &host);
    assert!(update.changed);
    assert_eq!(update.date, b"%Y-%m-%d@100");
    assert_eq!(update.time, b"%H:%M:%S@100");
    assert_eq!(
        host.formats(),
        vec![(100, b"%Y-%m-%d".to_vec()), (100, b"%H:%M:%S".to_vec())]
    );
    // Same timestamp again: no formatting at the next tick.
    assert!(!saver.update(100, &host).changed);
    assert_eq!(host.formats().len(), 2);
    *host.now.borrow_mut() = 101;
    assert!(saver.update(100, &host).changed);
    assert_eq!(host.formats().len(), 4);

    // Without the setting the labels are absent and update does nothing.
    let host_off = FakeHost::default();
    let mut off = GameSaver::new(&host_off, SCREEN);
    assert!(!off.plan().date.present && !off.plan().time.present);
    assert!(!off.update(1000, &host_off).changed);
    // The Korean format replacements only apply to the two known date patterns.
    host.set_string(b"ScreenSaverDateFormat", b"%A, %B %d");
    host.language.borrow_mut().clear();
    host.language.borrow_mut().extend_from_slice(b"ko_KR");
    *host.now.borrow_mut() = 200;
    let update = saver.update(100, &host);
    assert_eq!(update.date, "%A, %B %d일@200".as_bytes());
}

#[test]
fn decorations_select_a_bezel_compute_the_viewport_and_place_labels() {
    let host = game_host();
    host.conf
        .borrow_mut()
        .insert(b"global.bezel".to_vec(), b"default_other".to_vec());
    host.random.borrow_mut().push_back(1);
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    let plan = saver.plan();
    // default_other is preferred because its systems folder exists and it has an image.
    assert!(plan.has_decoration);
    assert_eq!(plan.decoration_path, b"/decos/other/default.png");
    assert_eq!(plan.decoration_x, 320.0);
    assert_eq!(plan.decoration_y, 240.0);
    assert_eq!(plan.decoration_max_width, 640.0);
    assert_eq!(plan.decoration_max_height, 480.0);
    // 200x100 fitted to 640x480 -> 640x320; px = py = 3.2; dx = 0, dy = 80.
    // (left 20, top 10, right 40, bottom 30) -> x=64, y=112, w=448, h=192
    assert_eq!(
        plan.viewport,
        Rect {
            x: 64,
            y: 112,
            width: 448,
            height: 192
        }
    );
    // Marquee takes the game place: 50% width, 16% height of viewport.
    assert!(plan.has_marquee);
    assert_eq!(plan.marquee_x, 64.0 + 448.0 * 0.50);
    assert_eq!(plan.marquee_y, 112.0 + 192.0 * 0.16);
    assert_eq!(plan.marquee_max_width, 448.0 * 0.40);
    assert_eq!(plan.marquee_max_height, 192.0 * 0.22);
    assert_eq!(plan.marquee_path, b"/marquee.png");
    // Labels: sz = 192/16 = 12; font height = 12*0.75+2.4 = 11.4 -> fh = 11; h = 192/4 = 48.
    assert!(plan.game_label.present && plan.system_label.present);
    assert_eq!(plan.game_label.x, 64.0);
    assert_eq!(plan.game_label.y, (112 + 192 - 48 - 11 / 2) as f32);
    assert_eq!(plan.game_label.width, 448.0);
    assert_eq!(plan.game_label.height, (48 - 11 / 2) as f32);
    assert_eq!(plan.game_label.font_size, 12);
    assert_eq!(plan.game_label.color, 0xFFFF_FFFF);
    assert_eq!(plan.game_label.glow_size, 3);
    assert!(plan.game_label.use_font_object);
    assert_eq!(plan.game_label.horizontal, 1);
    assert_eq!(plan.system_label.x, 64.0);
    assert_eq!(plan.system_label.y, (112 + 192 - 48 + 11 / 2) as f32);
    assert_eq!(plan.system_label.width, 448.0);
    assert_eq!(plan.system_label.height, (48 + 11 / 2) as f32);
    assert_eq!(plan.system_label.font_size, 7);
    assert_eq!(plan.system_label.color, 0xD0D0_D0FF);
    assert!(!plan.system_label.use_font_object);
    assert_eq!(plan.game_text, b"Game Seven");
    assert_eq!(plan.system_text, b"The Full System");

    // With the default set when the configured bezel does not match, and no `.png` in the info name.
    host.conf
        .borrow_mut()
        .insert(b"global.bezel".to_vec(), b"default".to_vec());
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    // default.png has no info file: the viewport stays full screen.
    assert_eq!(
        saver.plan().viewport,
        Rect {
            x: 0,
            y: 0,
            width: 640,
            height: 480
        }
    );
    assert_eq!(saver.plan().decoration_path, b"/decos/default/default.png");
    // The system set is found when there is no default set.
    host.decorations.borrow_mut().get_mut(&7).unwrap().remove(1);
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    assert_eq!(saver.plan().decoration_path, b"/decos/unglazed/default.png");

    // Vertical screens keep the computed viewport but show no decoration.
    host.random.borrow_mut().clear();
    host.conf
        .borrow_mut()
        .insert(b"global.bezel".to_vec(), b"default_other".to_vec());
    let mut vertical = GameSaver::new(&host, SCREEN);
    vertical.set_game(
        &host,
        Some(7),
        Screen {
            width: 480,
            height: 640,
            proportion: 1.0,
            is_vertical: true,
        },
    );
    assert!(!vertical.plan().has_decoration);
    assert_ne!(
        vertical.plan().viewport,
        Rect {
            x: 0,
            y: 0,
            width: 480,
            height: 640
        }
    );

    // The decoration set can be random, and "none" skips the sets.
    host.conf.borrow_mut().clear();
    host.set_string(b"ScreenSaverDecorations", b"games");
    host.random.borrow_mut().clear();
    host.random.borrow_mut().push_back(1);
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    assert_eq!(saver.plan().decoration_path, b"/decos/unglazed/default.png");
    host.set_string(b"ScreenSaverDecorations", b"none");
    host.random.borrow_mut().clear();
    let calls = host.random_calls.borrow().len();
    saver.set_game(&host, Some(7), SCREEN);
    assert!(!saver.plan().has_decoration);
    assert_eq!(host.random_calls.borrow().len(), calls);
}

#[test]
fn game_plan_edge_cases() {
    let host = game_host();
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    let with_game = saver.plan();
    // A null game clears the game labels, decoration and marquee but keeps the time and viewport.
    saver.set_game(&host, None, SCREEN);
    let cleared = saver.plan();
    assert_eq!(cleared.viewport, with_game.viewport);
    assert_eq!(cleared.date, with_game.date);
    assert_eq!(cleared.time, with_game.time);
    assert!(!cleared.has_decoration && !cleared.has_marquee);
    assert!(!cleared.game_label.present && !cleared.system_label.present);
    assert!(cleared.game_text.is_empty() && cleared.system_text.is_empty());

    // Game name labels off: decoration is kept, but no marquee or labels.
    host.set_bool(b"SlideshowScreenSaverGameName", false);
    saver.set_game(&host, Some(7), SCREEN);
    let plan = saver.plan();
    assert!(plan.has_decoration);
    assert!(!plan.has_marquee);
    assert!(!plan.game_label.present);
    assert!(!plan.system_label.present);

    // Invalid .info files keep the full screen viewport; a zero width, a float, missing fields.
    host.set_bool(b"SlideshowScreenSaverGameName", true);
    for bad in [
        b"not json".as_slice(),
        b"{\"top\":1,\"left\":2,\"bottom\":3,\"right\":4,\"width\":0,\"height\":10}",
        b"{\"top\":1,\"left\":2,\"bottom\":3,\"right\":4,\"width\":200,\"height\":100.5}",
        b"{\"top\":1,\"left\":2,\"width\":200,\"height\":100}",
    ] {
        host.texts
            .borrow_mut()
            .insert(b"/decos/other/default.info".to_vec(), bad.to_vec());
        host.conf
            .borrow_mut()
            .insert(b"global.bezel".to_vec(), b"default_other".to_vec());
        let mut saver = GameSaver::new(&host, SCREEN);
        saver.set_game(&host, Some(7), SCREEN);
        assert_eq!(
            saver.plan().viewport,
            Rect {
                x: 0,
                y: 0,
                width: 640,
                height: 480
            },
            "bad info: {}",
            String::from_utf8_lossy(bad)
        );
    }
}

#[test]
fn game_render_plans_cover_labels_video_fade_and_debug() {
    let host = game_host();
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    saver.set_opacity(200);

    // Base render with a marquee and a "systems" decoration: the marquee replaces the game label,
    // the system label is hidden, the date/time stay opaque.
    let render = saver.render(&host);
    assert_eq!(render.viewport, saver.plan().viewport);
    assert!(render.show_marquee && !render.show_game_label);
    assert_eq!(render.marquee_opacity, 200);
    assert!(!render.show_system_label);
    assert!(render.show_decoration && render.decoration_opacity == 200);
    assert!(render.show_date && render.date_opacity == 255);
    assert!(render.show_time && render.time_opacity == 255);
    assert!(!render.debug_rect);

    // Changing the setting makes the system label appear, even when a decoration exists.
    host.set_string(b"ScreenSaverDecorations", b"games");
    let render = saver.render(&host);
    assert!(render.show_system_label && render.system_label_opacity == 200);

    // Without a marquee, the game label is shown instead.
    host.files.borrow_mut().remove(b"/marquee.png".as_slice());
    host.regular.borrow_mut().remove(b"/marquee.png".as_slice());
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    saver.set_opacity(100);
    let render = saver.render(&host);
    assert!(render.show_game_label && render.game_label_opacity == 100);
    assert!(!render.show_marquee);

    // Video render: game info "never" hides the game labels; decoration stays at base opacity.
    host.exists(b"/marquee.png");
    let mut video = GameSaver::new(&host, SCREEN);
    video.set_game(&host, Some(7), SCREEN);
    video.set_opacity(200);
    let render = video.video_render(&host);
    assert!(!render.show_marquee && !render.show_game_label && !render.show_system_label);
    assert!(render.show_decoration && render.decoration_opacity == 200);
    assert!(render.show_date && render.show_time && !render.debug_rect);

    // With game info, the fade multiplies the label opacity; zero hides them.
    host.set_string(b"ScreenSaverGameInfo", b"start & end");
    host.set_bool(b"DebugImage", true);
    let viewport_width = video.plan().viewport.width as f32;
    let plan = video.video_set(&host);
    assert_eq!(plan.width, viewport_width);
    let render = video.video_render(&host);
    assert!(render.show_marquee && render.marquee_opacity == 200);
    assert!(render.debug_rect && render.debug_color == 0xFFFF_0090);
    let update = video.video_update(3850, true, &host);
    assert!(!update.changed);
    assert_eq!(video.video_time(), 3850);
    assert_eq!(video.video_fade(), 1.0);
    video.video_update(100, true, &host);
    assert_eq!(video.video_time(), 3950);
    assert!(video.video_fade() < 1.0);
    let opacity = video.video_render(&host).marquee_opacity;
    assert_eq!(opacity, (200.0f32 * video.video_fade()) as u8);
    // Without a video component, neither fade nor time moves.
    let fade = video.video_fade();
    let time = video.video_time();
    video.video_update(1000, false, &host);
    assert_eq!(video.video_fade(), fade);
    assert_eq!(video.video_time(), time);
    // Resetting a video puts the time and fade back.
    video.video_set(&host);
    assert_eq!(video.video_time(), 0);
    assert_eq!(video.video_fade(), 1.0);

    // Fade reaches zero between the start and end, then comes back at the end of the video.
    host.set_int(b"ScreenSaverSwapVideoTimeout", 10_000);
    let mut video = GameSaver::new(&host, SCREEN);
    video.set_game(&host, Some(7), SCREEN);
    video.set_opacity(255);
    video.video_set(&host);
    video.video_update(4200, false, &host); // no video component does not move
    assert_eq!(video.video_time(), 0);
    video.video_set(&host);
    video.video_update(4200, true, &host);
    assert_eq!(video.video_time(), 4200);
    assert_eq!(video.video_fade(), 1.0);
    video.video_update(1, true, &host);
    assert_eq!(video.video_fade(), 0.0);
    assert_eq!(video.video_time(), 4201);
    // At the end (10000 - 4000 = 6000), the label rises during [5850, 6000).
    video.video_update(1649, true, &host);
    assert_eq!(video.video_time(), 5850);
    assert_eq!(video.video_fade(), 0.0);
    video.video_update(100, true, &host);
    assert!(video.video_fade() > 0.0);
    assert_eq!(video.video_time(), 5950);
    let render = video.video_render(&host);
    assert!(render.show_game_label || render.show_marquee);
}

#[test]
fn image_and_video_layout_plans_follow_stretch_and_viewport() {
    let host = game_host();
    host.set_bool(b"SlideshowScreenSaverStretch", true);
    host.set_bool(b"StretchVideoOnScreenSaver", false);
    host.conf
        .borrow_mut()
        .insert(b"global.bezel".to_vec(), b"default_other".to_vec());
    let mut saver = GameSaver::new(&host, SCREEN);
    saver.set_game(&host, Some(7), SCREEN);
    let viewport = saver.plan().viewport;

    let image = saver.image_set(&host);
    assert_eq!(image.x, viewport.x as f32 + viewport.width as f32 / 2.0);
    assert_eq!(image.y, viewport.y as f32 + viewport.height as f32 / 2.0);
    assert_eq!(image.width, viewport.width as f32);
    assert_eq!(image.height, viewport.height as f32);
    assert!(image.stretch);

    let video_plan = saver.video_set(&host);
    assert_eq!(video_plan.x, image.x);
    assert_eq!(video_plan.width, image.width);
    assert!(!video_plan.stretch);

    host.set_bool(b"SlideshowScreenSaverStretch", false);
    host.set_bool(b"StretchVideoOnScreenSaver", true);
    assert!(!saver.image_set(&host).stretch);
    assert!(saver.video_set(&host).stretch);
}
