//! The battery and network icons of the status bar: when they show, the battery picture they choose and the text of
//! the battery percentage.

use crate::window;

/// What the platform battery watcher reports.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct BatteryInfo {
    pub has_battery: bool,
    pub level: i32,
    pub is_charging: bool,
}

/// The battery icon: one of the six pictures, or nothing when there is no battery.
pub struct BatteryIcon {
    info: BatteryInfo,
    dirty: bool,
    visible: bool,
    /// While charging, full, 75, 50, 25 and empty.
    paths: [Vec<u8>; 6],
}

impl BatteryIcon {
    pub fn new() -> Self {
        Self {
            info: BatteryInfo::default(),
            dirty: true,
            visible: true,
            paths: [
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
                Vec::new(),
            ],
        }
    }

    /// The watcher has new information.
    pub fn set_battery(&mut self, info: BatteryInfo) {
        self.info = info;
        self.dirty = true;
    }

    /// One of the six pictures of the theme.
    pub fn set_path(&mut self, index: usize, path: &[u8]) {
        if let Some(slot) = self.paths.get_mut(index) {
            *slot = path.to_vec();
        }
    }

    /// `picture`: None when the picture is not changed; Some when `setImage` is called with it, even if it is empty.
    pub fn update(
        &mut self,
        show_battery: &[u8],
        query: impl FnOnce() -> BatteryInfo,
    ) -> Option<BatteryIconUpdate> {
        if !self.dirty {
            return None;
        }
        if show_battery.is_empty() {
            self.info.has_battery = false;
        } else {
            self.info = query();
        }
        self.visible = self.info.has_battery;
        let picture = self.info.has_battery.then(|| {
            let paths: [&[u8]; 6] = std::array::from_fn(|index| self.paths[index].as_slice());
            window::battery_picture(self.info.level, self.info.is_charging, &paths).to_vec()
        });
        self.dirty = false;
        Some(BatteryIconUpdate {
            visible: self.visible,
            picture,
        })
    }
}

impl Default for BatteryIcon {
    fn default() -> Self {
        Self::new()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BatteryIconUpdate {
    pub visible: bool,
    pub picture: Option<Vec<u8>>,
}

/// The battery percentage as text.
pub struct BatteryText {
    info: BatteryInfo,
    dirty: bool,
    visible: bool,
}

impl BatteryText {
    pub fn new() -> Self {
        Self {
            info: BatteryInfo::default(),
            dirty: true,
            visible: true,
        }
    }

    pub fn set_battery(&mut self, info: BatteryInfo) {
        self.info = info;
        self.dirty = true;
    }

    pub fn update(
        &mut self,
        show_battery: &[u8],
        query: impl FnOnce() -> BatteryInfo,
    ) -> Option<BatteryTextUpdate> {
        if !self.dirty {
            return None;
        }
        if show_battery != b"text" {
            self.info.has_battery = false;
        } else {
            self.info = query();
        }
        self.visible = self.info.has_battery && self.info.level >= 0;
        let text = format!("{}%", self.info.level).into_bytes();
        self.dirty = false;
        Some(BatteryTextUpdate {
            visible: self.visible,
            text,
        })
    }
}

impl Default for BatteryText {
    fn default() -> Self {
        Self::new()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct BatteryTextUpdate {
    pub visible: bool,
    pub text: Vec<u8>,
}

/// The network or airplane mode icon.
pub struct NetworkIcon {
    connected: bool,
    plane_mode: bool,
    dirty: bool,
    visible: bool,
    network_icon: Vec<u8>,
    planemode_icon: Vec<u8>,
}

impl NetworkIcon {
    pub fn new() -> Self {
        Self {
            connected: false,
            plane_mode: false,
            dirty: true,
            visible: false,
            network_icon: Vec::new(),
            planemode_icon: Vec::new(),
        }
    }

    pub fn set_state(&mut self, connected: bool, plane_mode: bool) {
        self.connected = connected;
        self.plane_mode = plane_mode;
        self.dirty = true;
    }

    pub fn set_network_path(&mut self, path: &[u8]) {
        self.network_icon = path.to_vec();
    }

    pub fn set_planemode_path(&mut self, path: &[u8]) {
        self.planemode_icon = path.to_vec();
    }

    /// `picture`: Some when `visible` and `setImage` is called; None when hidden.
    pub fn update(&mut self, show_network: bool) -> Option<NetworkIconUpdate> {
        if !self.dirty {
            return None;
        }
        let network_connected = show_network && self.connected;
        let planemode_enabled = show_network && self.plane_mode;
        self.visible = network_connected || planemode_enabled;
        let picture = self.visible.then(|| {
            if planemode_enabled && !self.planemode_icon.is_empty() {
                self.planemode_icon.clone()
            } else {
                self.network_icon.clone()
            }
        });
        self.dirty = false;
        Some(NetworkIconUpdate {
            visible: self.visible,
            picture,
        })
    }
}

impl Default for NetworkIcon {
    fn default() -> Self {
        Self::new()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct NetworkIconUpdate {
    pub visible: bool,
    pub picture: Option<Vec<u8>>,
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_battery_icon_follows_the_watcher_and_the_setting() {
        let mut icon = BatteryIcon::new();
        let paths: [&[u8]; 6] = [
            b"charge".as_slice(),
            b"full".as_slice(),
            b"75".as_slice(),
            b"50".as_slice(),
            b"25".as_slice(),
            b"empty".as_slice(),
        ];
        for (index, path) in paths.iter().enumerate() {
            icon.set_path(index, path);
        }
        let battery = BatteryInfo {
            has_battery: true,
            level: 80,
            is_charging: false,
        };
        icon.set_battery(battery);
        let update = icon
            .update(b"icon", || BatteryInfo {
                has_battery: true,
                level: 80,
                is_charging: false,
            })
            .unwrap();
        assert!(update.visible);
        assert_eq!(update.picture.as_deref(), Some(b"full".as_slice()));
        // Nothing changed
        assert_eq!(icon.update(b"icon", BatteryInfo::default), None);
        // Turning the setting off hides it without asking the platform
        icon.set_battery(battery);
        let update = icon.update(b"", || unreachable!()).unwrap();
        assert!(!update.visible);
        assert_eq!(update.picture, None);
        // A charging battery uses the first picture even when its level is low
        icon.set_battery(battery);
        let update = icon
            .update(b"icon", || BatteryInfo {
                has_battery: true,
                level: 10,
                is_charging: true,
            })
            .unwrap();
        assert!(update.visible);
        assert_eq!(update.picture.as_deref(), Some(b"charge".as_slice()));
        // No battery hides the icon and does not ask for a picture
        icon.set_battery(battery);
        let update = icon.update(b"icon", BatteryInfo::default).unwrap();
        assert!(!update.visible);
        assert_eq!(update.picture, None);
    }

    #[test]
    fn the_battery_text_is_only_shown_with_the_text_setting() {
        let mut text = BatteryText::new();
        let battery = BatteryInfo {
            has_battery: true,
            level: 42,
            is_charging: false,
        };
        text.set_battery(battery);
        let update = text.update(b"text", || battery).unwrap();
        assert!(update.visible);
        assert_eq!(update.text, b"42%");
        assert_eq!(text.update(b"text", || battery), None);

        text.set_battery(BatteryInfo {
            has_battery: true,
            level: 7,
            is_charging: true,
        });
        let update = text.update(b"icon", || unreachable!()).unwrap();
        assert!(!update.visible);
        assert_eq!(update.text, b"7%");

        text.set_battery(battery);
        let update = text.update(b"text", BatteryInfo::default).unwrap();
        assert!(!update.visible);
        assert_eq!(update.text, b"0%");
    }

    #[test]
    fn the_network_icon_chooses_airplane_mode_first() {
        let mut icon = NetworkIcon::new();
        icon.set_network_path(b":/network.svg");
        icon.set_planemode_path(b":/plane.svg");
        icon.set_state(true, false);
        let update = icon.update(true).unwrap();
        assert!(update.visible);
        assert_eq!(update.picture.as_deref(), Some(b":/network.svg".as_slice()));
        // The setting turns it off
        icon.set_state(true, false);
        let update = icon.update(false).unwrap();
        assert!(!update.visible);
        assert_eq!(update.picture, None);
        // Airplane mode has its own picture
        icon.set_state(true, true);
        let update = icon.update(true).unwrap();
        assert!(update.visible);
        assert_eq!(update.picture.as_deref(), Some(b":/plane.svg".as_slice()));
        // Without an airplane picture it falls back to the network one
        icon.set_planemode_path(b"");
        icon.set_state(false, true);
        let update = icon.update(true).unwrap();
        assert!(update.visible);
        assert_eq!(update.picture.as_deref(), Some(b":/network.svg".as_slice()));
        // No change
        assert_eq!(icon.update(true), None);
    }
}
