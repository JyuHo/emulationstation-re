//! Where ES keeps its files: the XDG or Windows user folders, the defaults of each kind of file, the
//! `emulationstation.ini` configuration file, lookups, and the folders that ES makes at startup.
//!
//! Everything the system does is asked to a [`Host`]: the OS folders (their rules stay in C++ in
//! `PathsSystem.cpp`), and the disk. The decisions and the state of the paths are here, so they run the
//! same way on Linux, Windows and in the tests.

use crate::path;
use crate::rom_folders;
use std::collections::{BTreeMap, HashSet};

/// The file that can change the folders, next to ES or in its configuration folder.
pub const SETTINGS_FILENAME: &[u8] = b"emulationstation.ini";

/// What `PathsSystem::userFolders` gives.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct UserFolders {
    pub config: Vec<u8>,
    /// User data; on Windows portable, the library folder (games, saves, BIOS, screenshots...)
    pub data: Vec<u8>,
    pub cache: Vec<u8>,
    pub state: Vec<u8>,
    /// Themes, music, shaders, decorations... (the data folder on Linux and the Windows fallback)
    pub media: Vec<u8>,
    /// Installed standalone emulators (data/emulators on Linux, emulators/standalone on Windows portable)
    pub emulators: Vec<u8>,
    /// libretro cores (data/cores on Linux, emulators/cores on Windows portable)
    pub cores: Vec<u8>,
    /// The default folder of the games (home/ROMs, or library/roms on Windows portable)
    pub games: Vec<u8>,
}

/// What the paths need from the system. `PathsSystem` in C++ implements the OS folders and the C++
/// wrapper gives the disk operations, so that the cache of ES is the same as before.
pub trait Host {
    fn home(&self) -> Vec<u8>;
    fn files_folder(&self, program_folder: &[u8]) -> Vec<u8>;
    fn user_folders(&self, home: &[u8], is_home_chosen: bool) -> UserFolders;
    fn runtime_folder(&self, state: &[u8]) -> Vec<u8>;
    /// Most important first
    fn config_folders(&self) -> Vec<Vec<u8>>;
    fn data_folders(&self) -> Vec<Vec<u8>>;
    fn video_filter_folders(&self) -> Vec<Vec<u8>>;
    fn cwd(&self) -> Vec<u8>;
    /// Windows paths can start by `C:` or `//computer`.
    fn windows(&self) -> bool;

    fn exists(&self, path: &[u8]) -> bool;
    fn is_directory(&self, path: &[u8]) -> bool;
    fn is_regular_file(&self, path: &[u8]) -> bool;
    fn create_directory(&self, path: &[u8]) -> bool;
    /// The visible entries of a folder, as `getDirContent(path, false, false)` gives them.
    fn list_folder(&self, path: &[u8]) -> Vec<Vec<u8>>;
    fn copy_file(&self, from: &[u8], to: &[u8]) -> bool;
    fn set_mode(&self, path: &[u8], mode: u32);
    /// The lines of a text file, without their `\n`, as `std::getline` reads them.
    fn read_lines(&self, path: &[u8]) -> Vec<Vec<u8>>;
    /// The whole text without its UTF-8 mark, empty if it cannot be read.
    fn read_text(&self, path: &[u8]) -> Vec<u8>;
    /// Whether there is something at this path, without following a link.
    fn entry_exists(&self, path: &[u8]) -> bool;
    /// Whether this path itself is a folder, without following a link.
    fn entry_is_directory(&self, path: &[u8]) -> bool;
    fn rename(&self, from: &[u8], to: &[u8]) -> bool;
    /// Creates a folder and the ones above it, without the helper of `Paths`.
    fn create_folder_all(&self, path: &[u8]) -> bool;
    fn stderr(&self, text: &[u8]);
}

fn generic(host: &dyn Host, path: &[u8]) -> Vec<u8> {
    path::generic_with(path, host.windows()).into_owned()
}

fn normalize(host: &dyn Host, path: &[u8]) -> Vec<u8> {
    path::normalize_with(path, host.windows()).into_owned()
}

fn combine(host: &dyn Host, folder: &[u8], name: &[u8]) -> Vec<u8> {
    path::combine_with(folder, name, host.windows())
}

fn canonical(host: &dyn Host, path: &[u8]) -> Vec<u8> {
    if path.starts_with(b":/") {
        return path.to_vec();
    }

    let value = if path::is_absolute_with(path, host.windows()) {
        generic(host, path)
    } else if host.exists(path) {
        let joined = [host.cwd().as_slice(), b"/", path].concat();
        if path::is_absolute_with(&joined, host.windows()) {
            normalize(host, &generic(host, &joined))
        } else {
            canonical(host, &joined)
        }
    } else {
        generic(host, path)
    };
    normalize(host, &value)
}

fn resolve_relative(host: &dyn Host, path: &[u8], relative_to: &[u8], home: &[u8]) -> Vec<u8> {
    let (out, unfinished) = path::resolve_with(path, relative_to, home, host.windows());
    if unfinished {
        canonical(host, &out)
    } else {
        out
    }
}

/// The folder of ES and its user when no other is chosen.
#[derive(Clone, Debug, Default)]
pub struct Globals {
    home: Vec<u8>,
    home_overridden: bool,
    exe: Vec<u8>,
}

impl Globals {
    /// `Paths::getHomePath`: the OS home, else the current folder, kept once it is not empty.
    pub fn get_home(&mut self, host: &dyn Host) -> Vec<u8> {
        if !self.home.is_empty() {
            return self.home.clone();
        }

        let mut home = generic(host, &host.home());
        if home.is_empty() {
            home = host.cwd();
        }
        self.home = generic(host, &home);
        self.home.clone()
    }

    /// `Paths::setHomePath`. The home is normalized as it is when --home is given.
    pub fn set_home(&mut self, host: &dyn Host, path: &[u8]) -> Vec<u8> {
        self.home_overridden = true;
        self.home = generic(host, path);
        self.home.clone()
    }

    pub fn home_overridden(&self) -> bool {
        self.home_overridden
    }

    pub fn exe(&self) -> &[u8] {
        &self.exe
    }

    /// `Paths::setExePath`: the folder of the program, or what replaces it on Windows.
    pub fn set_exe(&mut self, host: &dyn Host, path: &[u8]) -> Vec<u8> {
        let mut folder = canonical(host, path);
        if host.is_regular_file(&folder) {
            folder = path::parent(&folder).to_vec();
        }
        self.exe = host.files_folder(&generic(host, &folder));
        self.exe.clone()
    }
}

/// The text fields of `Paths`, in the order of `es_rust_paths.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Field {
    Config = 0,
    Data,
    Cache,
    State,
    Runtime,
    Media,
    Emulators,
    Cores,
    DefaultRoms,
    ChosenRoms,
    Root,
    SystemConfFile,
    Log,
    ScreenShots,
    SaveStates,
    Music,
    UserMusic,
    Themes,
    UserThemes,
    KeyboardMappings,
    UserKeyboardMappings,
    Decorations,
    UserDecorations,
    Shaders,
    UserShaders,
    VideoFilters,
    UserVideoFilters,
    EmulationStation,
    TimeZones,
    Bios,
    RetroachievementSounds,
    UserRetroachievementSounds,
    UserManual,
    VersionInfo,
    Kodi,
    Roms,
}

impl Field {
    pub fn from_number(number: u8) -> Option<Self> {
        Some(match number {
            0 => Self::Config,
            1 => Self::Data,
            2 => Self::Cache,
            3 => Self::State,
            4 => Self::Runtime,
            5 => Self::Media,
            6 => Self::Emulators,
            7 => Self::Cores,
            8 => Self::DefaultRoms,
            9 => Self::ChosenRoms,
            10 => Self::Root,
            11 => Self::SystemConfFile,
            12 => Self::Log,
            13 => Self::ScreenShots,
            14 => Self::SaveStates,
            15 => Self::Music,
            16 => Self::UserMusic,
            17 => Self::Themes,
            18 => Self::UserThemes,
            19 => Self::KeyboardMappings,
            20 => Self::UserKeyboardMappings,
            21 => Self::Decorations,
            22 => Self::UserDecorations,
            23 => Self::Shaders,
            24 => Self::UserShaders,
            25 => Self::VideoFilters,
            26 => Self::UserVideoFilters,
            27 => Self::EmulationStation,
            28 => Self::TimeZones,
            29 => Self::Bios,
            30 => Self::RetroachievementSounds,
            31 => Self::UserRetroachievementSounds,
            32 => Self::UserManual,
            33 => Self::VersionInfo,
            34 => Self::Kodi,
            35 => Self::Roms,
            _ => return None,
        })
    }
}

/// The lists of `Paths`, in the order of `es_rust_paths.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum List {
    SystemConfig = 0,
    SystemData,
    AbsentFolders,
}

impl List {
    pub fn from_number(number: u8) -> Option<Self> {
        Some(match number {
            0 => Self::SystemConfig,
            1 => Self::SystemData,
            2 => Self::AbsentFolders,
            _ => return None,
        })
    }
}

/// The values that C++ can change through its references, given back before the Rust code uses them.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Mirror {
    pub chosen_roms_path: Vec<u8>,
    pub root_path: Vec<u8>,
    pub system_conf_file_path: Vec<u8>,
    pub log_path: Vec<u8>,
    pub screen_shots_path: Vec<u8>,
    pub save_states_path: Vec<u8>,
    pub music_path: Vec<u8>,
    pub user_music_path: Vec<u8>,
    pub themes_path: Vec<u8>,
    pub user_themes_path: Vec<u8>,
    pub keyboard_mappings_path: Vec<u8>,
    pub user_keyboard_mappings_path: Vec<u8>,
    pub decorations_path: Vec<u8>,
    pub user_decorations_path: Vec<u8>,
    pub shaders_path: Vec<u8>,
    pub user_shaders_path: Vec<u8>,
    pub video_filters_path: Vec<u8>,
    pub user_video_filters_path: Vec<u8>,
    pub retroachievement_sounds: Vec<u8>,
    pub user_retroachievement_sounds: Vec<u8>,
    pub emulation_station_path: Vec<u8>,
    pub time_zones_path: Vec<u8>,
    pub kodi_path: Vec<u8>,
    pub bios_path: Vec<u8>,
    pub version_info_path: Vec<u8>,
    pub user_manual_path: Vec<u8>,
    pub absent_folders: Vec<Vec<u8>>,
}

/// All the paths of `Paths`, as Rust keeps them.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct PathsState {
    pub config_path: Vec<u8>,
    pub data_path: Vec<u8>,
    pub cache_path: Vec<u8>,
    pub state_path: Vec<u8>,
    pub runtime_path: Vec<u8>,
    pub media_path: Vec<u8>,
    pub emulators_path: Vec<u8>,
    pub cores_path: Vec<u8>,
    pub default_roms_path: Vec<u8>,
    pub system_config_paths: Vec<Vec<u8>>,
    pub system_data_paths: Vec<Vec<u8>>,

    pub chosen_roms_path: Vec<u8>,
    pub absent_folders: Vec<Vec<u8>>,
    pub root_path: Vec<u8>,
    pub system_conf_file_path: Vec<u8>,
    pub log_path: Vec<u8>,
    pub screen_shots_path: Vec<u8>,
    pub save_states_path: Vec<u8>,
    pub music_path: Vec<u8>,
    pub user_music_path: Vec<u8>,
    pub themes_path: Vec<u8>,
    pub user_themes_path: Vec<u8>,
    pub keyboard_mappings_path: Vec<u8>,
    pub user_keyboard_mappings_path: Vec<u8>,
    pub decorations_path: Vec<u8>,
    pub user_decorations_path: Vec<u8>,
    pub shaders_path: Vec<u8>,
    pub user_shaders_path: Vec<u8>,
    pub video_filters_path: Vec<u8>,
    pub user_video_filters_path: Vec<u8>,
    pub emulation_station_path: Vec<u8>,
    pub time_zones_path: Vec<u8>,
    pub bios_path: Vec<u8>,
    pub retroachievement_sounds: Vec<u8>,
    pub user_retroachievement_sounds: Vec<u8>,
    pub user_manual_path: Vec<u8>,
    pub version_info_path: Vec<u8>,
    pub kodi_path: Vec<u8>,
}

const FOLDER_KEYS: [&[u8]; 20] = [
    b"bios",
    b"decorations",
    b"log",
    b"music",
    b"padtokey",
    b"retroachievementsounds",
    b"root",
    b"saves",
    b"screenshots",
    b"shaders",
    b"system.decorations",
    b"system.music",
    b"system.padtokey",
    b"system.retroachievementsounds",
    b"system.shaders",
    b"system.themes",
    b"system.videofilters",
    b"themes",
    b"timezones",
    b"videofilters",
];

const FILE_KEYS: [&[u8]; 4] = [b"config", b"kodi", b"manual", b"versioninfo"];

fn set_folder(state: &mut PathsState, key: &[u8], value: Vec<u8>) {
    match key {
        b"bios" => state.bios_path = value,
        b"decorations" => state.user_decorations_path = value,
        b"log" => state.log_path = value,
        b"music" => state.user_music_path = value,
        b"padtokey" => state.user_keyboard_mappings_path = value,
        b"retroachievementsounds" => state.user_retroachievement_sounds = value,
        b"root" => state.root_path = value,
        b"saves" => state.save_states_path = value,
        b"screenshots" => state.screen_shots_path = value,
        b"shaders" => state.user_shaders_path = value,
        b"system.decorations" => state.decorations_path = value,
        b"system.music" => state.music_path = value,
        b"system.padtokey" => state.keyboard_mappings_path = value,
        b"system.retroachievementsounds" => state.retroachievement_sounds = value,
        b"system.shaders" => state.shaders_path = value,
        b"system.themes" => state.themes_path = value,
        b"system.videofilters" => state.video_filters_path = value,
        b"themes" => state.user_themes_path = value,
        b"timezones" => state.time_zones_path = value,
        b"videofilters" => state.user_video_filters_path = value,
        _ => {}
    }
}

fn set_file(state: &mut PathsState, key: &[u8], value: Vec<u8>) {
    match key {
        b"config" => state.system_conf_file_path = value,
        b"kodi" => state.kodi_path = value,
        b"manual" => state.user_manual_path = value,
        b"versioninfo" => state.version_info_path = value,
        _ => {}
    }
}

fn first_existing_directory(host: &dyn Host, roots: &[Vec<u8>], name: &[u8]) -> Vec<u8> {
    for root in roots {
        let path = [root.as_slice(), b"/", name].concat();
        if host.is_directory(&path) {
            return path;
        }
    }
    Vec::new()
}

fn join(base: &[u8], suffix: &[u8]) -> Vec<u8> {
    [base, suffix].concat()
}

impl PathsState {
    /// The constructor of `Paths`: the user and system folders, then `emulationstation.ini`.
    pub fn initialize(host: &dyn Host, globals: &mut Globals) -> Self {
        let home = globals.get_home(host);
        let user = host.user_folders(&home, globals.home_overridden());

        let mut state = Self {
            config_path: user.config,
            data_path: user.data,
            cache_path: user.cache,
            state_path: user.state,
            runtime_path: Vec::new(),
            media_path: Vec::new(),
            emulators_path: Vec::new(),
            cores_path: Vec::new(),
            default_roms_path: Vec::new(),
            system_config_paths: host.config_folders(),
            system_data_paths: host.data_folders(),
            ..Self::default()
        };

        state.runtime_path = host.runtime_folder(&state.state_path);
        state.media_path = if user.media.is_empty() {
            state.data_path.clone()
        } else {
            user.media
        };
        state.emulators_path = if user.emulators.is_empty() {
            join(&state.data_path, b"/emulators")
        } else {
            user.emulators
        };
        state.cores_path = if user.cores.is_empty() {
            join(&state.data_path, b"/cores")
        } else {
            user.cores
        };
        state.default_roms_path = if user.games.is_empty() {
            join(&home, b"/ROMs")
        } else {
            user.games
        };

        state.emulation_station_path = globals.exe().to_vec();
        state.root_path = home.clone();

        state.log_path = state.state_path.clone();
        state.user_themes_path = join(&state.media_path, b"/themes");
        state.themes_path = first_existing_directory(host, &state.system_data_paths, b"themes");
        state.user_music_path = join(&state.media_path, b"/music");
        state.music_path = first_existing_directory(host, &state.system_data_paths, b"music");
        state.keyboard_mappings_path = join(&state.config_path, b"/padtokey");
        state.user_keyboard_mappings_path = state.keyboard_mappings_path.clone();
        state.bios_path = join(&state.data_path, b"/bios");
        state.screen_shots_path = join(&state.data_path, b"/screenshots");
        state.save_states_path = join(&state.data_path, b"/saves");
        state.user_retroachievement_sounds = join(&state.media_path, b"/sounds/retroachievements");
        state.user_manual_path = join(&state.media_path, b"/notice.pdf");
        state.user_shaders_path = join(&state.media_path, b"/shaders");
        state.user_decorations_path = join(&state.media_path, b"/decorations");
        state.decorations_path =
            first_existing_directory(host, &state.system_data_paths, b"decorations");
        if state.decorations_path.is_empty() {
            state.decorations_path =
                first_existing_directory(host, &state.system_data_paths, b"resources/decorations");
        }
        if state.decorations_path.is_empty() {
            let local = join(&state.emulation_station_path, b"/resources/decorations");
            if host.is_directory(&local) {
                state.decorations_path = local;
            }
        }

        state.user_video_filters_path = join(&state.media_path, b"/videofilters");
        for dir in host.video_filter_folders() {
            if host.is_directory(&dir) {
                state.video_filters_path = dir;
                break;
            }
        }

        // Windows portable has its own layout: the discovery of the sibling folders does not apply.
        let is_portable_layout = state.data_path == join(&home, b"/library")
            && state.media_path == join(&home, b"/media");
        if !is_portable_layout {
            state.load_custom_configuration(host, globals, false);
        }
        state.load_custom_configuration(host, globals, true);
        state
    }

    pub fn field(&self, field: Field) -> &[u8] {
        match field {
            Field::Config => &self.config_path,
            Field::Data => &self.data_path,
            Field::Cache => &self.cache_path,
            Field::State => &self.state_path,
            Field::Runtime => &self.runtime_path,
            Field::Media => &self.media_path,
            Field::Emulators => &self.emulators_path,
            Field::Cores => &self.cores_path,
            Field::DefaultRoms => &self.default_roms_path,
            Field::ChosenRoms => &self.chosen_roms_path,
            Field::Root => &self.root_path,
            Field::SystemConfFile => &self.system_conf_file_path,
            Field::Log => &self.log_path,
            Field::ScreenShots => &self.screen_shots_path,
            Field::SaveStates => &self.save_states_path,
            Field::Music => &self.music_path,
            Field::UserMusic => &self.user_music_path,
            Field::Themes => &self.themes_path,
            Field::UserThemes => &self.user_themes_path,
            Field::KeyboardMappings => &self.keyboard_mappings_path,
            Field::UserKeyboardMappings => &self.user_keyboard_mappings_path,
            Field::Decorations => &self.decorations_path,
            Field::UserDecorations => &self.user_decorations_path,
            Field::Shaders => &self.shaders_path,
            Field::UserShaders => &self.user_shaders_path,
            Field::VideoFilters => &self.video_filters_path,
            Field::UserVideoFilters => &self.user_video_filters_path,
            Field::EmulationStation => &self.emulation_station_path,
            Field::TimeZones => &self.time_zones_path,
            Field::Bios => &self.bios_path,
            Field::RetroachievementSounds => &self.retroachievement_sounds,
            Field::UserRetroachievementSounds => &self.user_retroachievement_sounds,
            Field::UserManual => &self.user_manual_path,
            Field::VersionInfo => &self.version_info_path,
            Field::Kodi => &self.kodi_path,
            Field::Roms => self.roms_path(),
        }
    }

    pub fn list(&self, list: List) -> &[Vec<u8>] {
        match list {
            List::SystemConfig => &self.system_config_paths,
            List::SystemData => &self.system_data_paths,
            List::AbsentFolders => &self.absent_folders,
        }
    }

    /// Takes back what the caller changed through a C++ reference.
    pub fn apply_mirror(&mut self, mirror: Mirror) {
        self.chosen_roms_path = mirror.chosen_roms_path;
        self.root_path = mirror.root_path;
        self.system_conf_file_path = mirror.system_conf_file_path;
        self.log_path = mirror.log_path;
        self.screen_shots_path = mirror.screen_shots_path;
        self.save_states_path = mirror.save_states_path;
        self.music_path = mirror.music_path;
        self.user_music_path = mirror.user_music_path;
        self.themes_path = mirror.themes_path;
        self.user_themes_path = mirror.user_themes_path;
        self.keyboard_mappings_path = mirror.keyboard_mappings_path;
        self.user_keyboard_mappings_path = mirror.user_keyboard_mappings_path;
        self.decorations_path = mirror.decorations_path;
        self.user_decorations_path = mirror.user_decorations_path;
        self.shaders_path = mirror.shaders_path;
        self.user_shaders_path = mirror.user_shaders_path;
        self.video_filters_path = mirror.video_filters_path;
        self.user_video_filters_path = mirror.user_video_filters_path;
        self.retroachievement_sounds = mirror.retroachievement_sounds;
        self.user_retroachievement_sounds = mirror.user_retroachievement_sounds;
        self.emulation_station_path = mirror.emulation_station_path;
        self.time_zones_path = mirror.time_zones_path;
        self.kodi_path = mirror.kodi_path;
        self.bios_path = mirror.bios_path;
        self.version_info_path = mirror.version_info_path;
        self.user_manual_path = mirror.user_manual_path;
        self.absent_folders = mirror.absent_folders;
    }

    pub fn roms_path(&self) -> &[u8] {
        if self.chosen_roms_path.is_empty() {
            &self.default_roms_path
        } else {
            &self.chosen_roms_path
        }
    }

    pub fn is_absent(&self, path: &[u8]) -> bool {
        self.absent_folders
            .iter()
            .any(|folder| folder.as_slice() == path)
    }

    /// Reads `emulationstation.ini`, discovers the standard folders next to it, or applies the lines
    /// that set the paths of the user.
    pub fn load_custom_configuration(
        &mut self,
        host: &dyn Host,
        globals: &mut Globals,
        overrides_only: bool,
    ) {
        let mut path = join(&self.emulation_station_path, b"/emulationstation.ini");
        if !host.exists(&path) {
            path = join(&self.config_path, b"/emulationstation.ini");
        }
        if !host.exists(&path) {
            return;
        }

        let relative_to = path::parent(&path).to_vec();
        let home = globals.get_home(host);
        let mut ret: BTreeMap<Vec<u8>, Vec<u8>> = BTreeMap::new();

        if !overrides_only {
            for &variable in &FOLDER_KEYS {
                if variable == b"root" {
                    ret.insert(variable.to_vec(), path::parent(&relative_to).to_vec());
                    continue;
                }
                if variable == b"log" {
                    ret.insert(variable.to_vec(), self.state_path.clone());
                    continue;
                }
                if let Some(name) = variable.strip_prefix(b"system.") {
                    let name = generic(host, name);
                    let dir = canonical(
                        host,
                        &[self.config_path.as_slice(), b"/", name.as_slice()].concat(),
                    );
                    if host.is_directory(&dir) {
                        ret.insert(variable.to_vec(), dir);
                    } else {
                        let dir = canonical(
                            host,
                            &[relative_to.as_slice(), b"/../system/", name.as_slice()].concat(),
                        );
                        if host.is_directory(&dir) {
                            ret.insert(variable.to_vec(), dir);
                        }
                    }
                } else {
                    let dir =
                        canonical(host, &[relative_to.as_slice(), b"/../", variable].concat());
                    if host.is_directory(&dir) {
                        ret.insert(variable.to_vec(), dir);
                    } else {
                        let dir = canonical(
                            host,
                            &[relative_to.as_slice(), b"/../system/", variable].concat(),
                        );
                        if host.is_directory(&dir) {
                            ret.insert(variable.to_vec(), dir);
                        }
                    }
                }
            }

            for &variable in &FILE_KEYS {
                let file = resolve_relative(host, variable, &relative_to, &home);
                if host.exists(&file) && !host.is_directory(&file) {
                    ret.insert(variable.to_vec(), file);
                }
            }
        } else {
            for line in host.read_lines(&path) {
                let Some(idx) = line.iter().position(|&byte| byte == b'=') else {
                    continue;
                };
                if line.first() == Some(&b'#') || line.first() == Some(&b';') {
                    continue;
                }

                let key = &line[..idx];
                let value: Vec<u8> = line[idx + 1..]
                    .iter()
                    .map(|&byte| if byte == b'\\' { b'/' } else { byte })
                    .collect();
                if !key.is_empty() && !value.is_empty() {
                    let dir = resolve_relative(host, &value, &relative_to, &home);
                    if host.is_directory(&dir) {
                        ret.insert(key.to_vec(), dir);
                    }
                }
            }
        }

        for &variable in &FOLDER_KEYS {
            if let Some(value) = ret.get(variable) {
                set_folder(self, variable, value.clone());
            }
        }
        for &variable in &FILE_KEYS {
            if let Some(value) = ret.get(variable) {
                set_file(self, variable, value.clone());
            }
        }
    }

    /// Looks for a file in the config folder, next to ES, then in the system folders.
    pub fn find_system_file(&self, host: &dyn Host, file_name: &[u8]) -> Vec<u8> {
        let roots = std::iter::empty()
            .chain(std::iter::once(self.config_path.as_slice()))
            .chain(std::iter::once(self.emulation_station_path.as_slice()))
            .chain(self.system_config_paths.iter().map(Vec::as_slice))
            .chain(self.system_data_paths.iter().map(Vec::as_slice));

        for root in roots {
            if root.is_empty() {
                continue;
            }
            let path = [root, b"/", file_name].concat();
            if host.exists(&path) {
                return path;
            }
        }
        Vec::new()
    }

    /// Looks for a file of the installation: next to ES, then in the system data folders, then the config.
    pub fn find_emulation_station_file(&self, host: &dyn Host, file_name: &[u8]) -> Vec<u8> {
        let roots = std::iter::empty()
            .chain(std::iter::once(self.emulation_station_path.as_slice()))
            .chain(self.system_data_paths.iter().map(Vec::as_slice))
            .chain(std::iter::once(self.config_path.as_slice()));

        for root in roots {
            if root.is_empty() {
                continue;
            }
            let path = [root, b"/", file_name].concat();
            if host.exists(&path) {
                return path;
            }
        }
        Vec::new()
    }

    /// Creates the folders ES needs and installs the ports and emulator shortcuts of a new install.
    pub fn create_user_directories(&self, host: &dyn Host) -> bool {
        let mut ok = true;

        for dir in [
            self.config_path.as_slice(),
            self.data_path.as_slice(),
            self.cache_path.as_slice(),
            self.state_path.as_slice(),
            self.runtime_path.as_slice(),
        ] {
            if host.is_directory(dir) {
                continue;
            }
            host.create_directory(dir);
            if !host.is_directory(dir) {
                host.stderr(&[&b"Could not create directory \""[..], dir, &b"\"\n"[..]].concat());
                ok = false;
            }
        }

        let roms = self.roms_path().to_vec();
        let optional = [
            self.bios_path.clone(),
            self.save_states_path.clone(),
            self.screen_shots_path.clone(),
            self.user_themes_path.clone(),
            self.user_music_path.clone(),
            self.user_shaders_path.clone(),
            self.user_decorations_path.clone(),
            self.user_video_filters_path.clone(),
            self.user_keyboard_mappings_path.clone(),
            self.user_retroachievement_sounds.clone(),
            join(&self.data_path, b"/gamelists"),
            join(&self.data_path, b"/collections"),
            self.emulators_path.clone(),
            self.cores_path.clone(),
            join(&self.config_path, b"/emulators"),
            roms.clone(),
        ];

        for dir in &optional {
            if dir.is_empty() || self.is_absent(dir) || host.is_directory(dir) {
                continue;
            }
            host.create_directory(dir);
            if !host.is_directory(dir) {
                host.stderr(&[&b"Could not create directory \""[..], dir, &b"\"\n"[..]].concat());
            }
        }

        if !self.is_absent(&roms) {
            self.install_default_games(host, &roms);
        }

        // The runtime folder holds flag files and stays private (XDG spec: mode 0700).
        host.set_mode(&self.runtime_path, 0o700);
        ok
    }

    /// A new folder gets the ports and shortcuts of the distribution, and the standard folders of the systems.
    pub fn install_default_games(&self, host: &dyn Host, roms_folder: &[u8]) {
        self.install_default_roms(host, roms_folder, b"ports", b"port");
        self.install_default_roms(host, roms_folder, b"emulators", b"emulator shortcut");
        self.install_rom_folders(host, roms_folder);
    }

    fn install_default_roms(
        &self,
        host: &dyn Host,
        roms_folder: &[u8],
        folder: &[u8],
        kind: &[u8],
    ) {
        let destination_root = combine(host, roms_folder, folder);
        if host.is_directory(&destination_root) {
            return;
        }

        host.create_directory(&destination_root);
        if !host.is_directory(&destination_root) {
            return;
        }

        let mut copied: HashSet<Vec<u8>> = HashSet::new();
        for root in &self.system_data_paths {
            let defaults = combine(host, root, folder);
            if !host.is_directory(&defaults) {
                continue;
            }

            for file in host.list_folder(&defaults) {
                if host.is_directory(&file) {
                    continue;
                }

                let name = path::file_name(&file).to_vec();
                if !copied.insert(name.clone()) {
                    continue;
                }

                let destination = combine(host, &destination_root, &name);
                if host.exists(&destination) {
                    continue;
                }

                if !host.copy_file(&file, &destination) {
                    let mut message = b"Could not install ".to_vec();
                    message.extend(kind);
                    message.extend(b" \"");
                    message.extend(&destination);
                    message.extend(b"\"\n");
                    host.stderr(&message);
                    continue;
                }

                host.set_mode(
                    &destination,
                    if name.ends_with(b".xml") {
                        0o644
                    } else {
                        0o755
                    },
                );
            }
        }
    }

    // Same rules as rom_folders.rs (the list of systems of Batocera and RetroBat, and the old segacd
    // folder that becomes megacd), with the host so the disk can be simulated.
    fn install_rom_folders(&self, host: &dyn Host, roms_folder: &[u8]) {
        let list = self.find_system_file(host, b"rom_folders.txt");
        if list.is_empty() || roms_folder.is_empty() {
            return;
        }

        let content = host.read_text(&list);
        let folders = rom_folders::parse(&content);
        if folders.iter().any(|name| name == b"megacd") {
            let old = combine(host, roms_folder, b"segacd");
            let new = combine(host, roms_folder, b"megacd");
            if host.entry_is_directory(&old) && !host.entry_exists(&new) {
                host.rename(&old, &new);
            }
        }

        for name in folders {
            let path = combine(host, roms_folder, &name);
            if !host.create_folder_all(&path) {
                host.stderr(
                    &[
                        &b"Could not create system folder \""[..],
                        path.as_slice(),
                        &b"\"\n"[..],
                    ]
                    .concat(),
                );
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    use std::collections::{BTreeMap, BTreeSet};

    #[derive(Clone, Debug, PartialEq, Eq)]
    enum Node {
        File(Vec<u8>),
        Dir,
    }

    #[derive(Clone, Debug)]
    struct FakeHost {
        home: Vec<u8>,
        folders: UserFolders,
        when_home_chosen: Option<UserFolders>,
        runtime: Option<Vec<u8>>,
        config_folders: Vec<Vec<u8>>,
        data_folders: Vec<Vec<u8>>,
        video_filters: Vec<Vec<u8>>,
        cwd: Vec<u8>,
        windows: bool,
        nodes: RefCell<BTreeMap<Vec<u8>, Node>>,
        modes: RefCell<BTreeMap<Vec<u8>, u32>>,
        messages: RefCell<Vec<Vec<u8>>>,
        fail_copy: RefCell<BTreeSet<Vec<u8>>>,
        deny_create: RefCell<BTreeSet<Vec<u8>>>,
        last_home_chosen: Cell<Option<bool>>,
    }

    impl FakeHost {
        fn new(home: &str, folders: UserFolders, windows: bool) -> Self {
            Self {
                home: home.as_bytes().to_vec(),
                folders,
                when_home_chosen: None,
                runtime: None,
                config_folders: Vec::new(),
                data_folders: Vec::new(),
                video_filters: Vec::new(),
                cwd: if windows {
                    b"C:/work".to_vec()
                } else {
                    b"/work".to_vec()
                },
                windows,
                nodes: RefCell::new(BTreeMap::new()),
                modes: RefCell::new(BTreeMap::new()),
                messages: RefCell::new(Vec::new()),
                fail_copy: RefCell::new(BTreeSet::new()),
                deny_create: RefCell::new(BTreeSet::new()),
                last_home_chosen: Cell::new(None),
            }
        }

        fn linux() -> Self {
            let home = "/home/me";
            let data = "/home/me/.local/share/emulationstation";
            let mut host = Self::new(
                home,
                UserFolders {
                    config: b"/home/me/.config/emulationstation".to_vec(),
                    data: data.as_bytes().to_vec(),
                    cache: b"/home/me/.cache/emulationstation".to_vec(),
                    state: b"/home/me/.local/state/emulationstation".to_vec(),
                    media: data.as_bytes().to_vec(),
                    emulators: [data, "/emulators"].concat().into_bytes(),
                    cores: [data, "/cores"].concat().into_bytes(),
                    games: b"/home/me/ROMs".to_vec(),
                },
                false,
            );
            host.runtime = Some(b"/run/user/1000/emulationstation".to_vec());
            host.config_folders = vec![b"/etc/xdg/emulationstation".to_vec()];
            host.data_folders = vec![
                b"/usr/local/share/emulationstation".to_vec(),
                b"/usr/share/emulationstation".to_vec(),
            ];
            host.video_filters = vec![b"/usr/lib/retroarch/filters/video".to_vec()];
            host
        }

        fn windows_portable() -> Self {
            let mut host = Self::new(
                "C:/ES",
                UserFolders {
                    config: b"C:/ES/config".to_vec(),
                    data: b"C:/ES/library".to_vec(),
                    cache: b"C:/ES/config/cache".to_vec(),
                    state: b"C:/ES/config".to_vec(),
                    media: b"C:/ES/media".to_vec(),
                    emulators: b"C:/ES/emulators/standalone".to_vec(),
                    cores: b"C:/ES/emulators/cores".to_vec(),
                    games: b"C:/ES/library/roms".to_vec(),
                },
                true,
            );
            host.config_folders = vec![b"C:/ProgramData/emulationstation".to_vec()];
            host.data_folders = vec![b"C:/ES".to_vec(), b"C:/share/emulationstation".to_vec()];
            host.video_filters = vec![b"C:/RetroArch-Win64/filters/video".to_vec()];
            host
        }

        fn windows_appdata() -> Self {
            let mut host = Self::new(
                "C:/Users/me",
                UserFolders {
                    config: b"C:/Users/me/AppData/Roaming/emulationstation".to_vec(),
                    data: b"C:/Users/me/AppData/Local/emulationstation/data".to_vec(),
                    cache: b"C:/Users/me/AppData/Local/emulationstation/cache".to_vec(),
                    state: b"C:/Users/me/AppData/Local/emulationstation/state".to_vec(),
                    media: b"C:/Users/me/AppData/Local/emulationstation/data".to_vec(),
                    emulators: b"C:/Users/me/AppData/Local/emulationstation/data/emulators"
                        .to_vec(),
                    cores: b"C:/Users/me/AppData/Local/emulationstation/data/cores".to_vec(),
                    games: b"C:/Users/me/ROMs".to_vec(),
                },
                true,
            );
            host.config_folders = vec![b"C:/ProgramData/emulationstation".to_vec()];
            host.data_folders = vec![b"C:/ES".to_vec(), b"C:/share/emulationstation".to_vec()];
            host.video_filters = vec![b"C:/RetroArch-Win64/filters/video".to_vec()];
            host
        }

        fn key(&self, path: &[u8]) -> Vec<u8> {
            let generic = path::generic_with(path, self.windows).into_owned();
            if generic.is_empty() && !path.is_empty() {
                return b"/".to_vec();
            }
            let is_drive = self.windows
                && ((generic.len() == 2 && generic[0].is_ascii_alphabetic() && generic[1] == b':')
                    || (generic.len() == 3
                        && generic[0].is_ascii_alphabetic()
                        && generic[1] == b':'
                        && generic[2] == b'/'));
            if is_drive {
                return if generic.ends_with(b"/") {
                    generic
                } else {
                    [generic.as_slice(), b"/"].concat()
                };
            }
            generic
        }

        fn prefixes(&self, path: &[u8]) -> Vec<Vec<u8>> {
            let mut key = self.key(path);
            let mut result = Vec::new();
            loop {
                result.push(key.clone());
                if key == b"/"
                    || key.is_empty()
                    || (self.windows && key.len() == 3 && key[1] == b':' && key[2] == b'/')
                {
                    break;
                }
                let parent = path::parent(&key).to_vec();
                let next = self.key(&parent);
                if next == key || next.is_empty() {
                    break;
                }
                key = next;
            }
            result
        }

        fn add_dir(&mut self, path: &[u8]) {
            let prefixes = self.prefixes(path);
            let mut nodes = self.nodes.borrow_mut();
            for prefix in prefixes {
                nodes.entry(prefix).or_insert(Node::Dir);
            }
        }

        fn write(&mut self, path: &[u8], content: &[u8]) {
            let parent = path::parent(path).to_vec();
            if !parent.is_empty() {
                self.add_dir(&parent);
            }
            self.nodes
                .borrow_mut()
                .insert(self.key(path), Node::File(content.to_vec()));
        }

        fn remove(&self, path: &[u8]) {
            self.nodes.borrow_mut().remove(&self.key(path));
        }

        fn has_file(&self, path: &[u8], content: &[u8]) -> bool {
            matches!(
                self.nodes.borrow().get(&self.key(path)),
                Some(Node::File(found)) if found == content
            )
        }

        fn mode_of(&self, path: &[u8]) -> Option<u32> {
            self.modes.borrow().get(&self.key(path)).copied()
        }

        fn messages(&self) -> Vec<String> {
            self.messages
                .borrow()
                .iter()
                .map(|message| String::from_utf8_lossy(message).into_owned())
                .collect()
        }
    }

    impl Host for FakeHost {
        fn home(&self) -> Vec<u8> {
            self.home.clone()
        }

        fn files_folder(&self, program_folder: &[u8]) -> Vec<u8> {
            if self.windows {
                let data = [program_folder, b"/runtime/data"].concat();
                if self.is_directory(&data) {
                    return data;
                }
            }
            program_folder.to_vec()
        }

        fn user_folders(&self, _home: &[u8], is_home_chosen: bool) -> UserFolders {
            self.last_home_chosen.set(Some(is_home_chosen));
            if is_home_chosen {
                if let Some(folders) = &self.when_home_chosen {
                    return folders.clone();
                }
            }
            self.folders.clone()
        }

        fn runtime_folder(&self, state: &[u8]) -> Vec<u8> {
            self.runtime
                .clone()
                .unwrap_or_else(|| [state, b"/run"].concat())
        }

        fn config_folders(&self) -> Vec<Vec<u8>> {
            self.config_folders.clone()
        }

        fn data_folders(&self) -> Vec<Vec<u8>> {
            self.data_folders.clone()
        }

        fn video_filter_folders(&self) -> Vec<Vec<u8>> {
            self.video_filters.clone()
        }

        fn cwd(&self) -> Vec<u8> {
            self.cwd.clone()
        }

        fn windows(&self) -> bool {
            self.windows
        }

        fn exists(&self, path: &[u8]) -> bool {
            self.nodes.borrow().contains_key(&self.key(path))
        }

        fn is_directory(&self, path: &[u8]) -> bool {
            matches!(self.nodes.borrow().get(&self.key(path)), Some(Node::Dir))
        }

        fn is_regular_file(&self, path: &[u8]) -> bool {
            matches!(
                self.nodes.borrow().get(&self.key(path)),
                Some(Node::File(_))
            )
        }

        fn create_directory(&self, path: &[u8]) -> bool {
            let key = self.key(path);
            if self.deny_create.borrow().contains(&key) {
                return false;
            }
            let prefixes = self.prefixes(path);
            if prefixes
                .iter()
                .any(|prefix| matches!(self.nodes.borrow().get(prefix), Some(Node::File(_))))
            {
                return false;
            }
            let mut nodes = self.nodes.borrow_mut();
            for prefix in prefixes.into_iter().rev() {
                nodes.insert(prefix, Node::Dir);
            }
            true
        }

        fn list_folder(&self, path: &[u8]) -> Vec<Vec<u8>> {
            let folder = self.key(path);
            if folder.is_empty() {
                return Vec::new();
            }
            let prefix = if folder.ends_with(b"/") {
                folder.clone()
            } else {
                [folder.as_slice(), b"/"].concat()
            };
            let mut names = BTreeSet::new();
            for entry in self.nodes.borrow().keys() {
                let Some(rest) = entry.strip_prefix(prefix.as_slice()) else {
                    continue;
                };
                if rest.is_empty() || rest.contains(&b'/') || rest.starts_with(b".") {
                    continue;
                }
                names.insert(rest.to_vec());
            }
            names
                .into_iter()
                .map(|name| [folder.as_slice(), b"/", name.as_slice()].concat())
                .collect()
        }

        fn copy_file(&self, from: &[u8], to: &[u8]) -> bool {
            let from_key = self.key(from);
            let to_key = self.key(to);
            if self.fail_copy.borrow().contains(&from_key)
                || self.fail_copy.borrow().contains(&to_key)
            {
                return false;
            }
            let content = match self.nodes.borrow().get(&from_key) {
                Some(Node::File(content)) => content.clone(),
                Some(Node::Dir) => return false,
                None => return true,
            };
            if matches!(self.nodes.borrow().get(&to_key), Some(Node::Dir)) {
                return false;
            }
            let parent = path::parent(&to_key).to_vec();
            if !parent.is_empty() && !self.create_directory(&parent) {
                return false;
            }
            self.nodes.borrow_mut().insert(to_key, Node::File(content));
            true
        }

        fn set_mode(&self, path: &[u8], mode: u32) {
            self.modes.borrow_mut().insert(self.key(path), mode);
        }

        fn read_lines(&self, path: &[u8]) -> Vec<Vec<u8>> {
            let nodes = self.nodes.borrow();
            let Some(Node::File(content)) = nodes.get(&self.key(path)) else {
                return Vec::new();
            };
            let mut lines = Vec::new();
            let mut start = 0;
            while start < content.len() {
                let end = content[start..]
                    .iter()
                    .position(|&byte| byte == b'\n')
                    .map_or(content.len(), |place| start + place);
                lines.push(content[start..end].to_vec());
                start = if end < content.len() { end + 1 } else { end };
            }
            lines
        }

        fn read_text(&self, path: &[u8]) -> Vec<u8> {
            let nodes = self.nodes.borrow();
            let Some(Node::File(content)) = nodes.get(&self.key(path)) else {
                return Vec::new();
            };
            content
                .strip_prefix(b"\xEF\xBB\xBF")
                .unwrap_or(content)
                .to_vec()
        }

        fn entry_exists(&self, path: &[u8]) -> bool {
            self.exists(path)
        }

        fn entry_is_directory(&self, path: &[u8]) -> bool {
            self.is_directory(path)
        }

        fn rename(&self, from: &[u8], to: &[u8]) -> bool {
            let from_key = self.key(from);
            let to_key = self.key(to);
            let mut nodes = self.nodes.borrow_mut();
            if !nodes.contains_key(&from_key) || nodes.contains_key(&to_key) {
                return false;
            }
            let prefix = [from_key.as_slice(), b"/"].concat();
            let moved: Vec<(Vec<u8>, Node)> = nodes
                .iter()
                .filter(|(path, _)| *path == &from_key || path.starts_with(&prefix))
                .map(|(path, node)| (path.clone(), node.clone()))
                .collect();
            for (path, _) in &moved {
                nodes.remove(path);
            }
            for (path, node) in moved {
                let new_path = if path == from_key {
                    to_key.clone()
                } else {
                    [to_key.as_slice(), &path[from_key.len()..]].concat()
                };
                nodes.insert(new_path, node);
            }
            true
        }

        fn create_folder_all(&self, path: &[u8]) -> bool {
            let key = self.key(path);
            if self.deny_create.borrow().contains(&key) {
                return false;
            }
            let prefixes = self.prefixes(path);
            if prefixes
                .iter()
                .any(|prefix| matches!(self.nodes.borrow().get(prefix), Some(Node::File(_))))
            {
                return false;
            }
            let mut nodes = self.nodes.borrow_mut();
            for prefix in prefixes.into_iter().rev() {
                nodes.insert(prefix, Node::Dir);
            }
            true
        }

        fn stderr(&self, text: &[u8]) {
            self.messages.borrow_mut().push(text.to_vec());
        }
    }

    fn assert_field(state: &PathsState, field: Field, expected: &str) {
        assert_eq!(
            String::from_utf8_lossy(state.field(field)),
            expected,
            "{field:?}"
        );
    }

    fn mirror_of(state: &PathsState) -> Mirror {
        Mirror {
            chosen_roms_path: state.chosen_roms_path.clone(),
            root_path: state.root_path.clone(),
            system_conf_file_path: state.system_conf_file_path.clone(),
            log_path: state.log_path.clone(),
            screen_shots_path: state.screen_shots_path.clone(),
            save_states_path: state.save_states_path.clone(),
            music_path: state.music_path.clone(),
            user_music_path: state.user_music_path.clone(),
            themes_path: state.themes_path.clone(),
            user_themes_path: state.user_themes_path.clone(),
            keyboard_mappings_path: state.keyboard_mappings_path.clone(),
            user_keyboard_mappings_path: state.user_keyboard_mappings_path.clone(),
            decorations_path: state.decorations_path.clone(),
            user_decorations_path: state.user_decorations_path.clone(),
            shaders_path: state.shaders_path.clone(),
            user_shaders_path: state.user_shaders_path.clone(),
            video_filters_path: state.video_filters_path.clone(),
            user_video_filters_path: state.user_video_filters_path.clone(),
            retroachievement_sounds: state.retroachievement_sounds.clone(),
            user_retroachievement_sounds: state.user_retroachievement_sounds.clone(),
            emulation_station_path: state.emulation_station_path.clone(),
            time_zones_path: state.time_zones_path.clone(),
            kodi_path: state.kodi_path.clone(),
            bios_path: state.bios_path.clone(),
            version_info_path: state.version_info_path.clone(),
            user_manual_path: state.user_manual_path.clone(),
            absent_folders: state.absent_folders.clone(),
        }
    }

    #[test]
    fn linux_defaults_and_system_folders() {
        let mut host = FakeHost::linux();
        host.write(b"/opt/es/emulationstation", b"binary");
        host.add_dir(b"/usr/share/emulationstation/themes");
        host.add_dir(b"/usr/local/share/emulationstation/music");
        host.add_dir(b"/usr/share/emulationstation/resources/decorations");
        host.add_dir(b"/opt/es/resources/decorations");
        host.add_dir(b"/usr/lib/retroarch/filters/video");

        let mut globals = Globals::default();
        globals.set_exe(&host, b"/opt/es/emulationstation");
        let state = PathsState::initialize(&host, &mut globals);

        assert_field(&state, Field::Config, "/home/me/.config/emulationstation");
        assert_field(
            &state,
            Field::Data,
            "/home/me/.local/share/emulationstation",
        );
        assert_field(&state, Field::Cache, "/home/me/.cache/emulationstation");
        assert_field(
            &state,
            Field::State,
            "/home/me/.local/state/emulationstation",
        );
        assert_field(&state, Field::Runtime, "/run/user/1000/emulationstation");
        assert_field(
            &state,
            Field::Media,
            "/home/me/.local/share/emulationstation",
        );
        assert_field(
            &state,
            Field::Emulators,
            "/home/me/.local/share/emulationstation/emulators",
        );
        assert_field(
            &state,
            Field::Cores,
            "/home/me/.local/share/emulationstation/cores",
        );
        assert_field(&state, Field::DefaultRoms, "/home/me/ROMs");
        assert_field(&state, Field::EmulationStation, "/opt/es");
        assert_field(&state, Field::Root, "/home/me");
        assert_field(&state, Field::Log, "/home/me/.local/state/emulationstation");
        assert_field(
            &state,
            Field::UserThemes,
            "/home/me/.local/share/emulationstation/themes",
        );
        assert_field(&state, Field::Themes, "/usr/share/emulationstation/themes");
        assert_field(
            &state,
            Field::UserMusic,
            "/home/me/.local/share/emulationstation/music",
        );
        assert_field(
            &state,
            Field::Music,
            "/usr/local/share/emulationstation/music",
        );
        assert_field(
            &state,
            Field::KeyboardMappings,
            "/home/me/.config/emulationstation/padtokey",
        );
        assert_field(
            &state,
            Field::UserKeyboardMappings,
            "/home/me/.config/emulationstation/padtokey",
        );
        assert_field(
            &state,
            Field::Bios,
            "/home/me/.local/share/emulationstation/bios",
        );
        assert_field(
            &state,
            Field::SaveStates,
            "/home/me/.local/share/emulationstation/saves",
        );
        assert_field(
            &state,
            Field::ScreenShots,
            "/home/me/.local/share/emulationstation/screenshots",
        );
        assert_field(
            &state,
            Field::UserRetroachievementSounds,
            "/home/me/.local/share/emulationstation/sounds/retroachievements",
        );
        assert_field(
            &state,
            Field::UserManual,
            "/home/me/.local/share/emulationstation/notice.pdf",
        );
        assert_field(
            &state,
            Field::UserShaders,
            "/home/me/.local/share/emulationstation/shaders",
        );
        assert_field(&state, Field::Shaders, "");
        assert_field(
            &state,
            Field::UserDecorations,
            "/home/me/.local/share/emulationstation/decorations",
        );
        assert_field(
            &state,
            Field::Decorations,
            "/usr/share/emulationstation/resources/decorations",
        );
        assert_field(
            &state,
            Field::UserVideoFilters,
            "/home/me/.local/share/emulationstation/videofilters",
        );
        assert_field(
            &state,
            Field::VideoFilters,
            "/usr/lib/retroarch/filters/video",
        );
        assert_field(&state, Field::Roms, "/home/me/ROMs");
        assert_eq!(state.field(Field::Roms), state.field(Field::DefaultRoms));
        assert_eq!(
            state.list(List::SystemConfig),
            &[b"/etc/xdg/emulationstation".to_vec()]
        );
        assert_eq!(
            state.list(List::SystemData),
            &[
                b"/usr/local/share/emulationstation".to_vec(),
                b"/usr/share/emulationstation".to_vec()
            ]
        );

        // A local resources folder is used when no system one has decorations.
        let mut host = FakeHost::linux();
        host.write(b"/opt/es/emulationstation", b"binary");
        host.add_dir(b"/opt/es/resources/decorations");
        host.add_dir(b"/usr/share/emulationstation/themes");
        let mut globals = Globals::default();
        globals.set_exe(&host, b"/opt/es/emulationstation");
        let state = PathsState::initialize(&host, &mut globals);
        assert_field(&state, Field::Decorations, "/opt/es/resources/decorations");
        assert_field(&state, Field::Themes, "/usr/share/emulationstation/themes");
        assert_field(&state, Field::Music, "");
        assert_field(&state, Field::VideoFilters, "");
    }

    #[test]
    fn home_and_exe_paths() {
        let mut host = FakeHost::linux();
        host.home.clear();
        host.write(b"/work/file", b"x");
        let mut globals = Globals::default();
        assert_eq!(globals.get_home(&host), b"/work");

        host.when_home_chosen = Some(UserFolders {
            config: b"/mnt/chosen/.config/emulationstation".to_vec(),
            ..host.folders.clone()
        });
        assert_eq!(globals.set_home(&host, br"/mnt/chosen/"), b"/mnt/chosen");
        assert!(globals.home_overridden());
        let mut chosen_globals = Globals::default();
        assert_eq!(
            chosen_globals.set_home(&host, br"C:\chosen\\"),
            b"C:/chosen"
        );
        assert_eq!(chosen_globals.get_home(&host), b"C:/chosen");
        assert_eq!(
            host.user_folders(&chosen_globals.get_home(&host), true)
                .config,
            b"/mnt/chosen/.config/emulationstation"
        );
        assert_eq!(host.last_home_chosen.get(), Some(true));

        assert_eq!(globals.set_exe(&host, b"/work/file"), b"/work".to_vec());
        assert_eq!(globals.set_exe(&host, b"/opt/es/"), b"/opt/es".to_vec());
        assert_eq!(globals.set_exe(&host, b":/builtin"), b":/builtin".to_vec());
        assert_eq!(globals.set_exe(&host, b"missing/../es"), b"es".to_vec());

        let mut windows = FakeHost::windows_portable();
        windows.write(b"C:/ES/es.exe", b"binary");
        windows.add_dir(b"C:/ES/runtime/data");
        let mut wglobals = Globals::default();
        assert_eq!(
            wglobals.set_exe(&windows, b"C:/ES/es.exe"),
            b"C:/ES/runtime/data"
        );
        windows.remove(b"C:/ES/runtime/data");
        assert_eq!(wglobals.set_exe(&windows, b"C:/ES/es.exe"), b"C:/ES");

        // Drive paths resolve .. and relative existing paths from the current folder.
        windows.write(b"C:/Apps/es.exe", b"binary");
        assert_eq!(
            wglobals.set_exe(&windows, b"C:/ES/../Apps/es.exe"),
            b"C:/Apps"
        );
        windows.write(b"bin/tool.exe", b"binary");
        windows.write(b"C:/work/bin/tool.exe", b"binary");
        assert_eq!(wglobals.set_exe(&windows, b"bin/tool.exe"), b"C:/work/bin");
        assert_eq!(
            wglobals.set_exe(&windows, br"\\?\C:\Apps\es.exe"),
            b"C:/Apps"
        );
    }

    #[test]
    fn windows_layouts_and_paths() {
        let host = FakeHost::windows_portable();
        let mut globals = Globals::default();
        globals.set_exe(&host, b"C:/ES/es.exe");
        let state = PathsState::initialize(&host, &mut globals);
        assert_field(&state, Field::Config, "C:/ES/config");
        assert_field(&state, Field::Data, "C:/ES/library");
        assert_field(&state, Field::Cache, "C:/ES/config/cache");
        assert_field(&state, Field::State, "C:/ES/config");
        assert_field(&state, Field::Runtime, "C:/ES/config/run");
        assert_field(&state, Field::Media, "C:/ES/media");
        assert_field(&state, Field::Emulators, "C:/ES/emulators/standalone");
        assert_field(&state, Field::Cores, "C:/ES/emulators/cores");
        assert_field(&state, Field::DefaultRoms, "C:/ES/library/roms");
        assert_field(&state, Field::Roms, "C:/ES/library/roms");
        assert_field(&state, Field::Root, "C:/ES");
        assert_field(&state, Field::Log, "C:/ES/config");
        assert_field(&state, Field::Bios, "C:/ES/library/bios");
        assert_field(&state, Field::SaveStates, "C:/ES/library/saves");
        assert_field(&state, Field::ScreenShots, "C:/ES/library/screenshots");
        assert_field(&state, Field::UserThemes, "C:/ES/media/themes");
        assert_field(&state, Field::UserMusic, "C:/ES/media/music");
        assert_field(&state, Field::UserShaders, "C:/ES/media/shaders");
        assert_field(&state, Field::UserDecorations, "C:/ES/media/decorations");
        assert_field(&state, Field::UserVideoFilters, "C:/ES/media/videofilters");
        assert_field(
            &state,
            Field::UserRetroachievementSounds,
            "C:/ES/media/sounds/retroachievements",
        );
        assert_field(&state, Field::UserManual, "C:/ES/media/notice.pdf");
        assert_field(&state, Field::KeyboardMappings, "C:/ES/config/padtokey");
        assert_field(&state, Field::UserKeyboardMappings, "C:/ES/config/padtokey");
        assert_eq!(
            state.list(List::SystemConfig),
            &[b"C:/ProgramData/emulationstation".to_vec()]
        );

        // The AppData layout is not portable: the discovery next to emulationstation.ini applies.
        let mut host = FakeHost::windows_appdata();
        host.write(b"C:/ES/es.exe", b"binary");
        host.add_dir(b"C:/themes");
        host.add_dir(b"C:/Users/me/AppData/Roaming/emulationstation/shaders");
        host.add_dir(b"C:/system/decorations");
        host.write(b"C:/ES/emulationstation.ini", b"# file\n");
        let mut globals = Globals::default();
        globals.set_exe(&host, b"C:/ES/es.exe");
        let state = PathsState::initialize(&host, &mut globals);
        assert_field(
            &state,
            Field::Config,
            "C:/Users/me/AppData/Roaming/emulationstation",
        );
        assert_field(
            &state,
            Field::Data,
            "C:/Users/me/AppData/Local/emulationstation/data",
        );
        assert_eq!(state.field(Field::Media), state.field(Field::Data));
        assert_field(&state, Field::DefaultRoms, "C:/Users/me/ROMs");
        assert_field(&state, Field::UserThemes, "C:/themes");
        assert_field(
            &state,
            Field::Shaders,
            "C:/Users/me/AppData/Roaming/emulationstation/shaders",
        );
        assert_field(&state, Field::UserDecorations, "C:/system/decorations");
        assert_field(&state, Field::Decorations, "C:/system/decorations");
        assert_field(
            &state,
            Field::Log,
            "C:/Users/me/AppData/Local/emulationstation/state",
        );

        // The portable layout is only skipped when both the library and the media folder are its own.
        let mut host = FakeHost::windows_portable();
        host.write(b"C:/ES/es.exe", b"binary");
        host.folders.media = b"C:/ES/other-media".to_vec();
        host.write(b"C:/ES/emulationstation.ini", b"# file\n");
        host.add_dir(b"C:/system/decorations");
        let mut globals = Globals::default();
        globals.set_exe(&host, b"C:/ES/es.exe");
        let state = PathsState::initialize(&host, &mut globals);
        assert_field(&state, Field::Media, "C:/ES/other-media");
        assert_field(&state, Field::Decorations, "C:/system/decorations");
        assert_field(&state, Field::UserDecorations, "C:/system/decorations");
    }

    #[test]
    fn configuration_discovery_and_overrides() {
        let mut host = FakeHost::linux();
        host.write(b"/opt/es/emulationstation", b"binary");
        host.add_dir(b"/opt/decorations");
        host.add_dir(b"/opt/themes");
        host.add_dir(b"/opt/system/decorations");
        host.add_dir(b"/home/me/.config/emulationstation/themes");
        host.add_dir(b"/home/me/.config/emulationstation/padtokey");
        host.write(b"/opt/es/emulationstation.ini", b"# empty\n");
        let mut globals = Globals::default();
        globals.set_exe(&host, b"/opt/es/emulationstation");
        let mut state = PathsState::initialize(&host, &mut globals);
        assert_field(&state, Field::Root, "/opt");
        assert_field(&state, Field::Log, "/home/me/.local/state/emulationstation");
        assert_field(
            &state,
            Field::Themes,
            "/home/me/.config/emulationstation/themes",
        );
        assert_field(&state, Field::UserThemes, "/opt/themes");
        assert_field(&state, Field::Decorations, "/opt/system/decorations");
        assert_field(&state, Field::UserDecorations, "/opt/decorations");
        assert_field(
            &state,
            Field::KeyboardMappings,
            "/home/me/.config/emulationstation/padtokey",
        );

        // Overrides: absolute paths, \ replaced by /, comments and ignored lines.
        host.write(
            b"/opt/es/emulationstation.ini",
            b"# comment=1\n; other=1\nnoequal\n=emptykey\nempty=\n\
saves=/mnt/saves\\new\n\
bios=/mnt/bios\n\
system.shaders=/opt/system/shaders\n\
shaders=/mnt/shaders\n\
root=/mnt/root\n\
config=/mnt/config/dir\n\
unknown=/mnt/unknown\n\
themes=./themes\n",
        );
        host.add_dir(b"/mnt/saves/new");
        host.add_dir(b"/mnt/bios");
        host.add_dir(b"/opt/system/shaders");
        host.add_dir(b"/mnt/shaders");
        host.add_dir(b"/mnt/root");
        host.add_dir(b"/mnt/unknown");
        host.add_dir(b"/opt/es/themes");
        host.add_dir(b"/mnt/config/dir");
        state.load_custom_configuration(&host, &mut globals, true);
        assert_field(&state, Field::SaveStates, "/mnt/saves/new");
        assert_field(&state, Field::Bios, "/mnt/bios");
        assert_field(&state, Field::Shaders, "/opt/system/shaders");
        assert_field(&state, Field::UserShaders, "/mnt/shaders");
        assert_field(&state, Field::Root, "/mnt/root");
        assert_field(&state, Field::SystemConfFile, "/mnt/config/dir");
        assert_field(&state, Field::UserThemes, "/opt/es/themes");
        // unknown keys and non-directory values are ignored
        assert_field(
            &state,
            Field::Themes,
            "/home/me/.config/emulationstation/themes",
        );

        // Relative ./ paths resolve against the folder of the ini, and ~/ against home.
        host.write(
            b"/opt/es/emulationstation.ini",
            b"screenshots=./shots\nsaves=~/saves\nbios=/missing\n",
        );
        host.add_dir(b"/opt/es/shots");
        host.add_dir(b"/home/me/saves");
        state.load_custom_configuration(&host, &mut globals, true);
        assert_field(&state, Field::ScreenShots, "/opt/es/shots");
        assert_field(&state, Field::SaveStates, "/home/me/saves");
        assert_field(&state, Field::Bios, "/mnt/bios");

        // The configuration file of the config folder is used when there is none next to ES.
        host.remove(b"/opt/es/emulationstation.ini");
        host.write(
            b"/home/me/.config/emulationstation/emulationstation.ini",
            b"music=/mnt/music\nthemes=/mnt/themes\n",
        );
        host.add_dir(b"/mnt/music");
        host.add_dir(b"/mnt/themes");
        state.load_custom_configuration(&host, &mut globals, true);
        assert_field(&state, Field::UserMusic, "/mnt/music");
        assert_field(&state, Field::UserThemes, "/mnt/themes");

        // Discovery finds the files named config/manual/versioninfo/kodi next to the current folder
        // (FileSystem::resolveRelativePath leaves a plain name as it is).
        host.write(b"config", b"file");
        host.write(b"manual", b"file");
        host.write(b"versioninfo", b"file");
        host.write(b"kodi", b"file");
        state.load_custom_configuration(&host, &mut globals, false);
        assert_field(&state, Field::SystemConfFile, "config");
        assert_field(&state, Field::UserManual, "manual");
        assert_field(&state, Field::VersionInfo, "versioninfo");
        assert_field(&state, Field::Kodi, "kodi");
    }

    #[test]
    fn lookups_absent_and_directories() {
        let mut host = FakeHost::linux();
        host.write(b"/opt/es/emulationstation", b"binary");
        host.write(b"/etc/xdg/emulationstation/config.cfg", b"x");
        host.write(b"/home/me/.config/emulationstation/config.cfg", b"x");
        host.write(b"/usr/share/emulationstation/data.cfg", b"x");
        host.write(b"/opt/es/version.info", b"x");
        host.write(b"/home/me/.config/emulationstation/about.info", b"x");

        let mut globals = Globals::default();
        globals.set_exe(&host, b"/opt/es/emulationstation");
        let mut state = PathsState::initialize(&host, &mut globals);

        assert_eq!(
            state.find_system_file(&host, b"config.cfg"),
            b"/home/me/.config/emulationstation/config.cfg".to_vec()
        );
        assert_eq!(state.find_system_file(&host, b"missing"), Vec::<u8>::new());
        assert_eq!(
            state.find_emulation_station_file(&host, b"version.info"),
            b"/opt/es/version.info".to_vec()
        );
        assert_eq!(
            state.find_emulation_station_file(&host, b"data.cfg"),
            b"/usr/share/emulationstation/data.cfg".to_vec()
        );
        assert_eq!(
            state.find_emulation_station_file(&host, b"about.info"),
            b"/home/me/.config/emulationstation/about.info".to_vec()
        );

        // The chosen folders and the absent ones are synced back from the C++ mirror.
        let mut mirror = mirror_of(&state);
        state.apply_mirror(mirror.clone());
        assert_field(&state, Field::Roms, "/home/me/ROMs");
        mirror.chosen_roms_path = b"/mnt/games".to_vec();
        mirror.absent_folders = vec![b"/mnt/games".to_vec(), b"/mnt/bios".to_vec()];
        state.apply_mirror(mirror);
        assert_field(&state, Field::Roms, "/mnt/games");
        assert!(state.is_absent(b"/mnt/games"));
        assert!(state.is_absent(b"/mnt/bios"));
        assert!(!state.is_absent(b"/mnt/other"));

        let mut mirror = mirror_of(&state);
        mirror.chosen_roms_path.clear();
        mirror.absent_folders.clear();
        state.apply_mirror(mirror);

        // A file blocks ROMs and the bios: the errors are told, the other folders are made, and
        // the return value only tells whether the XDG roots were made.
        host.write(b"/home/me/ROMs", b"blocks the folder");
        host.write(b"/home/me/.local/share/emulationstation/bios", b"blocked");
        assert!(state.create_user_directories(&host));
        assert_eq!(
            host.messages(),
            vec![
                "Could not create directory \"/home/me/.local/share/emulationstation/bios\"\n",
                "Could not create directory \"/home/me/ROMs\"\n",
            ]
        );
        for created in [
            "/home/me/.config/emulationstation",
            "/home/me/.local/share/emulationstation",
            "/home/me/.cache/emulationstation",
            "/home/me/.local/state/emulationstation",
            "/run/user/1000/emulationstation",
            "/home/me/.local/share/emulationstation/saves",
            "/home/me/.local/share/emulationstation/screenshots",
            "/home/me/.local/share/emulationstation/shaders",
            "/home/me/.local/share/emulationstation/decorations",
            "/home/me/.local/share/emulationstation/videofilters",
            "/home/me/.local/share/emulationstation/gamelists",
            "/home/me/.local/share/emulationstation/collections",
            "/home/me/.local/share/emulationstation/emulators",
            "/home/me/.local/share/emulationstation/cores",
            "/home/me/.config/emulationstation/emulators",
        ] {
            assert!(host.is_directory(created.as_bytes()), "{created}");
        }
        assert_eq!(
            host.mode_of(b"/run/user/1000/emulationstation"),
            Some(0o700)
        );
    }

    #[test]
    fn installs_default_games_and_rom_folders() {
        let mut host = FakeHost::linux();
        host.write(b"/opt/es/emulationstation", b"binary");
        host.write(
            b"/usr/local/share/emulationstation/ports/start.sh",
            b"#!/bin/sh\n",
        );
        host.add_dir(b"/usr/share/emulationstation/ports");
        host.write(
            b"/usr/share/emulationstation/ports/start.sh",
            b"#!/bin/sh\n",
        );
        host.write(b"/usr/share/emulationstation/ports/other.xml", b"<x/>");
        host.write(b"/usr/share/emulationstation/ports/.hidden", b"no");
        host.add_dir(b"/usr/share/emulationstation/ports/subdir");
        host.write(
            b"/usr/share/emulationstation/emulators/run.sh",
            b"#!/bin/sh\n",
        );
        host.write(
            b"/usr/share/emulationstation/rom_folders.txt",
            b"# list\nnes\nsnes\nsnes\n../bad\nmegacd\ndreamcast\n",
        );
        host.add_dir(b"/home/me/ROMs/segacd");
        host.write(b"/home/me/ROMs/dreamcast", b"a file blocks the folder");
        host.fail_copy
            .borrow_mut()
            .insert(b"/usr/share/emulationstation/ports/other.xml".to_vec());

        let mut globals = Globals::default();
        globals.set_exe(&host, b"/opt/es/emulationstation");
        let state = PathsState::initialize(&host, &mut globals);
        state.install_default_games(&host, b"/home/me/ROMs");

        assert!(host.has_file(b"/home/me/ROMs/ports/start.sh", b"#!/bin/sh\n"));
        assert!(!host.exists(b"/home/me/ROMs/ports/.hidden"));
        assert!(!host.exists(b"/home/me/ROMs/ports/subdir"));
        assert!(!host.exists(b"/home/me/ROMs/ports/other.xml"));
        assert!(host.has_file(b"/home/me/ROMs/emulators/run.sh", b"#!/bin/sh\n"));
        assert_eq!(host.mode_of(b"/home/me/ROMs/ports/start.sh"), Some(0o755));
        assert_eq!(host.mode_of(b"/home/me/ROMs/emulators/run.sh"), Some(0o755));
        assert!(host.is_directory(b"/home/me/ROMs/nes"));
        assert!(host.is_directory(b"/home/me/ROMs/snes"));
        assert!(host.is_directory(b"/home/me/ROMs/megacd"));
        assert!(!host.exists(b"/home/me/ROMs/segacd"));
        assert_eq!(
            host.messages(),
            vec![
                "Could not install port \"/home/me/ROMs/ports/other.xml\"\n",
                "Could not create system folder \"/home/me/ROMs/dreamcast\"\n",
            ]
        );

        // If the destination folders exist, nothing is installed in them; the blocked system
        // folder still says why it could not be created.
        host.messages.borrow_mut().clear();
        state.install_default_games(&host, b"/home/me/ROMs");
        assert_eq!(
            host.messages(),
            vec!["Could not create system folder \"/home/me/ROMs/dreamcast\"\n"]
        );

        // createUserDirectories calls installDefaultGames unless the folder is absent.
        let mut host = FakeHost::linux();
        host.write(b"/opt/es/emulationstation", b"binary");
        host.write(
            b"/usr/share/emulationstation/ports/start.sh",
            b"#!/bin/sh\n",
        );
        host.write(b"/usr/share/emulationstation/ports/other.xml", b"<x/>");
        host.write(b"/usr/share/emulationstation/rom_folders.txt", b"nes\n");
        let mut globals = Globals::default();
        globals.set_exe(&host, b"/opt/es/emulationstation");
        let mut state = PathsState::initialize(&host, &mut globals);
        assert!(state.create_user_directories(&host));
        assert!(host.has_file(b"/home/me/ROMs/ports/start.sh", b"#!/bin/sh\n"));
        assert_eq!(host.mode_of(b"/home/me/ROMs/ports/other.xml"), Some(0o644));
        assert!(host.is_directory(b"/home/me/ROMs/nes"));

        // An absent ROMs folder is not created and does not get the default games.
        let mut mirror = mirror_of(&state);
        mirror.chosen_roms_path = b"/mnt/absent".to_vec();
        mirror.absent_folders = vec![b"/mnt/absent".to_vec()];
        state.apply_mirror(mirror);
        let mut host2 = FakeHost::linux();
        host2.write(
            b"/usr/share/emulationstation/ports/start.sh",
            b"#!/bin/sh\n",
        );
        assert!(state.create_user_directories(&host2));
        assert!(!host2.exists(b"/mnt/absent"));
        assert!(!host2.exists(b"/mnt/absent/ports"));
    }

    #[test]
    fn home_chosen_is_given_to_the_os() {
        let mut host = FakeHost::linux();
        host.when_home_chosen = Some(UserFolders {
            config: b"/mnt/user/emulationstation/config".to_vec(),
            data: b"/mnt/user/emulationstation/data".to_vec(),
            cache: b"/mnt/user/emulationstation/cache".to_vec(),
            state: b"/mnt/user/emulationstation/state".to_vec(),
            media: b"/mnt/user/emulationstation/data".to_vec(),
            emulators: b"/mnt/user/emulationstation/data/emulators".to_vec(),
            cores: b"/mnt/user/emulationstation/data/cores".to_vec(),
            games: b"/mnt/user/ROMs".to_vec(),
        });
        let mut globals = Globals::default();
        globals.set_home(&host, b"/mnt/user");
        let state = PathsState::initialize(&host, &mut globals);
        assert_eq!(host.last_home_chosen.get(), Some(true));
        assert_field(&state, Field::Config, "/mnt/user/emulationstation/config");
        assert_field(&state, Field::Data, "/mnt/user/emulationstation/data");
        assert_field(&state, Field::DefaultRoms, "/mnt/user/ROMs");
        assert_field(&state, Field::Root, "/mnt/user");
    }

    #[test]
    fn non_utf8_paths_are_bytes() {
        let mut host = FakeHost::linux();
        host.home = b"/home/\xFF".to_vec();
        host.folders.config = b"/home/\xFF/.config/emulationstation".to_vec();
        host.folders.data = b"/home/\xFF/.local/share/emulationstation".to_vec();
        host.folders.media = host.folders.data.clone();
        host.folders.games = b"/home/\xFF/ROMs".to_vec();
        host.add_dir(b"/home/\xFF/.config/emulationstation/padtokey");
        let mut globals = Globals::default();
        let state = PathsState::initialize(&host, &mut globals);
        assert_eq!(state.root_path, b"/home/\xFF");
        assert_eq!(
            state.keyboard_mappings_path,
            b"/home/\xFF/.config/emulationstation/padtokey"
        );
    }
}
