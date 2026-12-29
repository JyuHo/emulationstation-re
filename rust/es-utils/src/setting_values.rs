//! The values of the settings of ES, with those that it has at first. Only the ones that the user changed are written.

use crate::settings::{self, Value};
use std::collections::BTreeMap;
use std::io;
use std::path::Path;

/// On at first
const ON: &[&str] = &[
    "AllImagesAsync",
    "AsyncImages",
    "CheckBiosesAtLaunch",
    "CheckUpdatesAtStartup",
    "CollectionShowSystemInfo",
    "ControlCenter",
    "DrawClock",
    "DrawGunCrosshair",
    "HiddenSystemsShowGames",
    "HideConsole",
    "HideUniqueGroups",
    "MenuBackdropBlur",
    "MoveCarousel",
    "OnlineMenuitem",
    "OptimizeVRAM",
    "OptimizeVideo",
    "QuickSystemSelect",
    "RemoveMultiDiskContent",
    "RenderOnDemand",
    "RetroachievementsMenuitem",
    "RightStickVolume",
    "SaveGamelistsOnExit",
    "ScrapeDescription",
    "ScrapeNames",
    "ScrapeOverWrite",
    "ScrapePadToKey",
    "ScrapeRatings",
    "ScreenSaverControls",
    "ScreenSaverMarquee",
    "ShowCheevosIcon",
    "ShowControllerActivity",
    "ShowControllerBattery",
    "ShowControllerNotifications",
    "TiltNavigation",
    "ShowExit",
    "ShowFoldersFirst",
    "ShowGunIconOnGames",
    "ShowGunsNotifications",
    "ShowHelpPrompts",
    "ShowNetworkIndicator",
    "ShowParentFolder",
    "ShowSpinnerIconOnGames",
    "ShowTrackballIconOnGames",
    "ShowVersionsIcon",
    "ShowWheelIconOnGames",
    "SlideshowScreenSaverGameName",
    "SortAllSystems",
    "SplashScreen",
    "SplashScreenProgress",
    "StopMusicOnScreenSaver",
    "ThreadedLoading",
    "UseFileCache",
    "UseOSK",
    "VSync",
    "VideoAudio",
    "VideoLowersMusic",
    "VideoPreviews",
    "VolumePopup",
    "audio.bgmusic",
    "audio.display_titles",
    "audio.thememusics",
];

/// Off at first
const OFF: &[&str] = &[
    "BackgroundJoystickInput",
    "BuildMultiDiskContentCache",
    "CheevosCheckIndexesAtStart",
    "ClockMode12",
    "Debug",
    "DrawFramerate",
    "EcoMode",
    "EnableSounds",
    "ExitOnRebootRequired",
    "FavoritesFirst",
    "FirstJoystickOnly",
    "ForceDisableFilters",
    "ForceKid",
    "ForceKiosk",
    "FullscreenBorderless",
    "GameOptionsAtNorth",
    "GroupCloneGames",
    "HideWindow",
    "HideWindowFullReinit",
    "IgnoreGamelist",
    "IgnoreLeadingArticles",
    "InvertButtons",
    "LoadEmptySystems",
    "LocalArt",
    "NetPlayAutomaticallyCreateLobby",
    "NetPlayCheckIndexesAtStart",
    "NetPlayShowMissingGames",
    "NetPlayShowOnlyRelayServerGames",
    "Overscan",
    "PackGamelists",
    "ParseGamelistOnly",
    "PreloadMedias",
    "PreloadUI",
    "PublicWebAccess",
    "ScrapeShortTitle",
    "ScrapeVideos",
    "ScreenSaverDateTime",
    "ScreenSaverOmxPlayer",
    "ScreenSaverVideoMute",
    "ScrollLoadMedias",
    "ShowFilenames",
    "ShowHiddenFiles",
    "ShowOnlyExit",
    "ShowVersionSelectorOnLaunch",
    "SlideshowScreenSaverCustomImageSource",
    "SlideshowScreenSaverCustomVideoSource",
    "SlideshowScreenSaverRecurse",
    "SlideshowScreenSaverStretch",
    "SlideshowScreenSaverVideoRecurse",
    "StartupOnGameList",
    "SteamGridDBPreferred",
    "StretchVideoOnScreenSaver",
    "TTS",
    "TextSubpixel",
    "VideoOmxPlayer",
    "WebServices",
    "Windowed",
    "audio.persystem",
];

const NUMBERS: &[(&str, i32)] = &[
    ("AntiAliasing", 0),
    ("FpsLimit", 0),
    ("IndexDirectoryDepth", 0),
    ("MonitorID", -1),
    ("MusicVolume", 128),
    ("RecentlyScrappedFilter", 3),
    ("ScraperMediaFilter", 1),
    ("ScraperResizeHeight", 0),
    ("ScraperResizeWidth", 640),
    ("ScreenHeight", 0),
    ("ScreenOffsetX", 0),
    ("ScreenOffsetY", 0),
    ("ScreenRotate", 0),
    ("ScreenSaverSwapImageTimeout", 10_000),
    ("ScreenSaverSwapVideoTimeout", 30_000),
    ("ScreenSaverTime", 300_000),
    ("ScreenWidth", 0),
    ("SystemVolume", 95),
    ("WindowHeight", 0),
    ("WindowWidth", 0),
    ("audio.display_titles_time", 10),
];

const TEXTS: &[(&str, &str)] = &[
    ("AudioCard", "default"),
    ("AudioDevice", "Master"),
    ("CollectionSystemsAuto", "all,favorites"),
    ("ControlCenterHotkey", "select"),
    ("FolderViewMode", "never"),
    ("GameTransitionStyle", "auto"),
    ("GamelistViewStyle", "automatic"),
    ("INPUT P1", "DEFAULT"),
    ("INPUT P1NAME", "DEFAULT"),
    ("INPUT P2", "DEFAULT"),
    ("INPUT P2NAME", "DEFAULT"),
    ("INPUT P3", "DEFAULT"),
    ("INPUT P3NAME", "DEFAULT"),
    ("INPUT P4", "DEFAULT"),
    ("INPUT P4NAME", "DEFAULT"),
    ("INPUT P5", "DEFAULT"),
    ("INPUT P5NAME", "DEFAULT"),
    ("INPUT P6NAME", "DEFAULT"),
    ("INPUT P7NAME", "DEFAULT"),
    ("INPUT P8NAME", "DEFAULT"),
    ("OMXAudioDev", "both"),
    ("Overclock", "none"),
    ("PowerSaverMode", "default"),
    ("Scraper", "ScreenScraper"),
    ("ScrapperImageSrc", "ss"),
    ("ScrapperLogoSrc", "wheel"),
    ("ScrapperThumbSrc", "box-2D"),
    ("ScreenSaverBehavior", "dim"),
    ("ScreenSaverDateFormat", "%Y-%m-%d"),
    ("ScreenSaverDecorations", "systems"),
    ("ScreenSaverGameInfo", "never"),
    ("ScreenSaverTimeFormat", "%H:%M:%S"),
    ("ShowBattery", "text"),
    ("TiltNavigationSensitivity", "normal"),
    ("TiltNavigationSpeed", "normal"),
    ("SlideshowScreenSaverImageFilter", ".png,.jpg"),
    ("SlideshowScreenSaverVideoFilter", ".mp4,.avi"),
    ("SortSystems", "manufacturer"),
    ("StartupSystem", "lastsystem"),
    ("TransitionStyle", "auto"),
    ("UIMode", "Full"),
    ("UIMode_passkey", "aaaba"),
    ("UpdateChannel", "stable"),
];

/// Texts that are empty at first
const EMPTY: &[&str] = &[
    "AlternateSplashScreen",
    "BiosFolder",
    "CheevosWebAPIKey",
    "CollectionSystemsCustom",
    "DefaultGridSize",
    "GamesDBAPIKey",
    "HfsDBPassword",
    "HfsDBUser",
    "HiddenSystems",
    "IGDBClientID",
    "IGDBSecret",
    "Language",
    "RomsFolder",
    "SavesFolder",
    "ScreenScraperDevID",
    "ScreenScraperDevPassword",
    "ScreenScraperPass",
    "ScreenScraperUser",
    "ScreenshotsFolder",
    "ShowTags",
    "SteamGridDBAPIKey",
    "ThemeColorSet",
    "ThemeGamelistView",
    "ThemeIconSet",
    "ThemeMenu",
    "ThemeRegionName",
    "ThemeSet",
    "ThemeSystemView",
    "UseCustomCollectionsSystemEx",
    "WebAccessPassword",
];

/// What the command line gives, that is never written
const UNSAVED: &[&str] = &[
    "AlternateSplashScreen",
    "BuildMultiDiskContentCache",
    "Debug",
    "DebugGrid",
    "DebugImage",
    "DebugMouse",
    "DebugText",
    "ExitOnRebootRequired",
    "ForceKid",
    "ForceKiosk",
    "FullscreenBorderless",
    "HideConsole",
    "IgnoreGamelist",
    "MonitorID",
    "PackGamelists",
    "ScreenHeight",
    "ScreenOffsetX",
    "ScreenOffsetY",
    "ScreenRotate",
    "ScreenWidth",
    "ShowExit",
    "SplashScreen",
    "SplashScreenProgress",
    "WindowHeight",
    "WindowWidth",
    "Windowed",
];

/// The memory of the pictures, in MB, for the memory of the computer. Zero: it is not known.
fn picture_memory(memory: u64) -> i32 {
    match memory >> 20 {
        0..=1024 => 128,
        1025..=2048 => 256,
        2049..=4096 => 384,
        _ => 512,
    }
}

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Kind {
    Bool,
    Int,
    Float,
    Text,
}

impl Kind {
    /// The first kind that has a name wins.
    const ORDER: [Kind; 4] = [Kind::Text, Kind::Bool, Kind::Int, Kind::Float];

    fn of(value: &Value) -> Self {
        match value {
            Value::Bool(_) => Kind::Bool,
            Value::Int(_) => Kind::Int,
            Value::Float(_) => Kind::Float,
            Value::Text(_) => Kind::Text,
        }
    }
}

/// What a setting is worth when nothing gave it a value
fn nothing(kind: Kind) -> Value {
    match kind {
        Kind::Bool => Value::Bool(false),
        Kind::Int => Value::Int(0),
        Kind::Float => Value::Float(0.0),
        Kind::Text => Value::Text(Vec::new()),
    }
}

type Values = BTreeMap<Vec<u8>, Value>;

/// The same name can have a value of each kind.
pub struct Settings {
    /// In the order of `Kind`
    values: [Values; 4],
    first: [Values; 4],
    is_changed: bool,
}

impl Settings {
    /// `memory`: the one of the computer, in bytes.
    pub fn new(memory: u64) -> Self {
        let mut values: [Values; 4] = Default::default();
        let mut add = |name: &str, value: Value| {
            values[Kind::of(&value) as usize].insert(name.into(), value);
        };
        ON.iter().for_each(|name| add(name, Value::Bool(true)));
        OFF.iter().for_each(|name| add(name, Value::Bool(false)));
        for (name, number) in NUMBERS {
            add(name, Value::Int(*number));
        }
        add("MaxVRAM", Value::Int(picture_memory(memory)));
        add("GunMoveTolerence", Value::Float(2.5));
        for (name, text) in TEXTS {
            add(name, Value::Text((*text).into()));
        }
        EMPTY
            .iter()
            .for_each(|name| add(name, Value::Text(Vec::new())));
        Self {
            first: values.clone(),
            values,
            is_changed: false,
        }
    }

    pub fn get(&self, kind: Kind, name: &[u8]) -> Option<&Value> {
        self.values[kind as usize].get(name)
    }

    /// False if it had this value.
    pub fn set(&mut self, name: &[u8], value: Value) -> bool {
        let kind = Kind::of(&value);
        match self.get(kind, name) {
            Some(old) if *old == value => return false,
            None if value == nothing(Kind::Text) => return false,
            _ => {}
        }
        self.values[kind as usize].insert(name.into(), value);
        self.is_changed |= !UNSAVED.iter().any(|unsaved| unsaved.as_bytes() == name);
        true
    }

    pub fn kind(&self, name: &[u8]) -> Option<Kind> {
        let mut kinds = Kind::ORDER.into_iter();
        kinds.find(|kind| self.get(*kind, name).is_some())
    }

    /// The names of the texts
    pub fn texts(&self) -> impl Iterator<Item = &[u8]> {
        self.values[Kind::Text as usize].keys().map(Vec::as_slice)
    }

    /// All the names: those of the texts, then the ones of the other kinds
    pub fn names(&self) -> impl Iterator<Item = &[u8]> {
        let kinds = Kind::ORDER.into_iter();
        kinds.flat_map(|kind| self.values[kind as usize].keys().map(Vec::as_slice))
    }

    /// Reads a file over the values, and gives the names of those that changed.
    pub fn load(&mut self, path: &Path) -> Result<Vec<Vec<u8>>, String> {
        let mut names = Vec::new();
        for (name, value) in settings::read(path)? {
            if self.set(&name, value) {
                names.push(name);
            }
        }
        // it was on or off before it was a text
        let old = self.values[Kind::Bool as usize].remove(&b"UseCustomCollectionsSystem"[..]);
        if old == Some(Value::Bool(false)) {
            let name = b"UseCustomCollectionsSystemEx".to_vec();
            self.values[Kind::Text as usize].insert(name, Value::Text(b"false".into()));
        }
        self.is_changed = false;
        Ok(names)
    }

    /// The values that are not the first ones
    fn changes(&self) -> Vec<(&[u8], Value)> {
        let mut changes = Vec::new();
        for (values, first) in self.values.iter().zip(&self.first) {
            for (name, value) in values {
                let is_first = match first.get(name) {
                    Some(first) => first == value,
                    None => *value == nothing(Kind::of(value)),
                };
                if !is_first && !UNSAVED.iter().any(|unsaved| unsaved.as_bytes() == name) {
                    changes.push((name.as_slice(), value.clone()));
                }
            }
        }
        changes
    }

    /// Writes the file if a value changed since the last time, and tells if it did. After a failure, the next call tries again.
    pub fn save(&mut self, path: &Path) -> io::Result<bool> {
        if !self.is_changed {
            return Ok(false);
        }
        settings::save(path, &self.changes())?;
        self.is_changed = false;
        Ok(true)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn text(text: &str) -> Value {
        Value::Text(text.into())
    }

    #[test]
    fn first_values() {
        let settings = Settings::new(3 << 30);
        assert_eq!(settings.get(Kind::Int, b"MaxVRAM"), Some(&Value::Int(384)));
        assert_eq!(
            settings.get(Kind::Text, b"Scraper"),
            Some(&text("ScreenScraper"))
        );
        assert_eq!(settings.get(Kind::Text, b"VSync"), None);
        assert_eq!(settings.kind(b"VSync"), Some(Kind::Bool));
        assert!(settings.changes().is_empty());
        for (memory, size) in [(0, 128), (1024, 128), (1025, 256), (2049, 384), (4097, 512)] {
            assert_eq!(picture_memory(memory << 20), size);
        }
    }

    #[test]
    fn changes_are_kept() {
        let path = std::env::temp_dir().join(format!("es-values-{}.cfg", std::process::id()));
        let mut settings = Settings::new(0);
        assert!(!settings.set(b"new", text("")));
        assert!(!settings.set(b"VSync", Value::Bool(true)));
        assert!(settings.set(b"Windowed", Value::Bool(true)));
        assert!(!settings.save(&path).unwrap()); // the command line gives it
        assert!(settings.set(b"new", text("a")));
        assert!(settings.set(b"new", Value::Int(3)));
        assert_eq!(settings.kind(b"new"), Some(Kind::Text));
        assert!(settings.set(b"off", Value::Bool(false))); // as if it had no value
        assert!(settings.save(&path).unwrap());
        assert!(!settings.save(&path).unwrap());

        let mut other = Settings::new(0);
        assert_eq!(other.load(&path).unwrap(), [b"new", b"new"]);
        assert_eq!(other.changes().len(), 2);
        assert!(!other.save(&path).unwrap());

        let old = "<config><bool name='UseCustomCollectionsSystem' value='false'/></config>";
        std::fs::write(&path, old).unwrap();
        other.load(&path).unwrap();
        let name = b"UseCustomCollectionsSystemEx";
        assert_eq!(other.get(Kind::Text, name), Some(&text("false")));
        assert_eq!(other.kind(b"UseCustomCollectionsSystem"), None);
        std::fs::remove_file(&path).unwrap();

        assert!(other.set(b"new", text("b")));
        assert!(other.save(Path::new("/nothing/here/es.cfg")).is_err());
        assert!(other.is_changed);
    }
}
