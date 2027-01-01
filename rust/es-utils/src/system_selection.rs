//! The visible systems, their groups and the system that has a name or is chosen at random.
//! The systems and their settings stay in C++; the rules ask them through [`Host`].

use crate::compare::compare_ignore_case;
use std::collections::HashSet;

/// What the rules need from `SystemData`, the settings and the list of the systems.
pub trait Host {
    type Node: Copy + Eq;

    fn is_collection(&self, system: Self::Node) -> bool;
    fn is_group_system(&self, system: Self::Node) -> bool;
    fn is_game_system(&self, system: Self::Node) -> bool;
    fn is_hidden(&self, system: Self::Node) -> bool;
    fn name(&self, system: Self::Node) -> Vec<u8>;
    /// `None` when the system has no environment.
    fn group(&self, system: Self::Node) -> Option<Vec<u8>>;
    fn auto_ungroup(&self, system: Self::Node) -> bool;
    /// `Settings::getBool(key)`, with the key as bytes.
    fn bool_setting(&self, key: &[u8]) -> bool;
    fn is_ui_mode_full(&self) -> bool;
    fn load_empty_systems(&self) -> bool;
    fn total_games(&self, system: Self::Node) -> i32;
    fn has_theme(&self, system: Self::Node) -> bool;
    fn system_count(&self) -> usize;
    fn system_at(&self, place: usize) -> Self::Node;
    /// `Randomizer::random(count)`, called only when there is at least one visible system.
    fn random(&self, count: usize) -> usize;
}

fn setting_key(prefix: &[u8]) -> Vec<u8> {
    let mut key = prefix.to_vec();
    key.extend_from_slice(b".ungroup");
    key
}

/// The user does not want this system in its group, or does not want this group.
pub fn is_ungrouped<H: Host>(host: &H, system: H::Node) -> bool {
    let group = host.group(system).unwrap_or_default();
    if host.bool_setting(&setting_key(&group)) {
        return true;
    }
    let name = host.name(system);
    host.bool_setting(&setting_key(&name))
}

/// A system that is in a group, unless the user or the system config opted out.
pub fn is_group_child<H: Host>(host: &H, system: H::Node) -> bool {
    let Some(group) = host.group(system) else {
        return false;
    };
    if group.is_empty() || host.auto_ungroup(system) {
        return false;
    }
    !is_ungrouped(host, system)
}

/// Whether the list of the systems shows this system.
pub fn is_visible<H: Host>(host: &H, system: H::Node) -> bool {
    if host.is_collection(system) {
        if host.name(system) != b"favorites"
            && !host.is_ui_mode_full()
            && host.total_games(system) == 0
        {
            return false;
        }
        return true;
    }

    if is_group_child(host, system) {
        return false;
    }

    if !host.is_hidden(system) && (host.load_empty_systems() || host.total_games(system) > 0) {
        return true;
    }
    false
}

/// A visible game system chosen at random, or `None` when there is none.
pub fn random_system<H: Host>(host: &H) -> Option<H::Node> {
    let mut visible = Vec::new();
    for place in 0..host.system_count() {
        let system = host.system_at(place);
        if host.is_game_system(system) && is_visible(host, system) {
            visible.push(system);
        }
    }
    if visible.is_empty() {
        return None;
    }

    // The host random is in range; guard a bad one instead of panicking.
    let index = host.random(visible.len()).min(visible.len() - 1);
    Some(visible[index])
}

/// The names of the systems that belong to a group, each once, in the order of the systems.
pub fn group_child_names<H: Host>(host: &H, group_name: &[u8]) -> Vec<Vec<u8>> {
    let mut seen = HashSet::new();
    let mut names = Vec::new();
    for place in 0..host.system_count() {
        let system = host.system_at(place);
        let Some(group) = host.group(system) else {
            continue;
        };
        if group != group_name {
            continue;
        }
        let name = host.name(system);
        if seen.insert(name.clone()) {
            names.push(name);
        }
    }
    names
}

/// The group system that shows the games of this child, or the system itself.
pub fn parent_group<H: Host>(host: &H, system: H::Node) -> H::Node {
    if !is_group_child(host, system) || host.is_group_system(system) {
        return system;
    }

    let mut group = None;
    for place in 0..host.system_count() {
        let other = host.system_at(place);
        if !host.is_group_system(other) {
            continue;
        }
        let group = group.get_or_insert_with(|| host.group(system).unwrap_or_default());
        if host.name(other) == *group {
            return other;
        }
    }
    system
}

/// The first system whose name is the same without regard to case, or `None`.
pub fn find_system<H: Host>(host: &H, name: &[u8]) -> Option<H::Node> {
    for place in 0..host.system_count() {
        let system = host.system_at(place);
        if compare_ignore_case(&host.name(system), name) == 0 {
            return Some(system);
        }
    }
    None
}

/// The first visible system that has a theme, or `None`.
pub fn first_visible_system<H: Host>(host: &H) -> Option<H::Node> {
    for place in 0..host.system_count() {
        let system = host.system_at(place);
        if host.has_theme(system) && is_visible(host, system) {
            return Some(system);
        }
    }
    None
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::RefCell;
    use std::collections::HashMap;

    #[derive(Clone, Default)]
    struct System {
        name: Vec<u8>,
        group: Option<Vec<u8>>,
        auto_ungroup: bool,
        collection: bool,
        group_system: bool,
        game: bool,
        hidden: bool,
        theme: bool,
        total_games: i32,
    }

    struct Model {
        systems: RefCell<Vec<System>>,
        settings: HashMap<Vec<u8>, bool>,
        ui_full: bool,
        load_empty: bool,
        random: usize,
        calls: RefCell<Vec<String>>,
    }

    impl Host for Model {
        type Node = usize;

        fn is_collection(&self, system: usize) -> bool {
            self.systems.borrow()[system].collection
        }
        fn is_group_system(&self, system: usize) -> bool {
            self.systems.borrow()[system].group_system
        }
        fn is_game_system(&self, system: usize) -> bool {
            self.systems.borrow()[system].game
        }
        fn is_hidden(&self, system: usize) -> bool {
            self.systems.borrow()[system].hidden
        }
        fn name(&self, system: usize) -> Vec<u8> {
            self.systems.borrow()[system].name.clone()
        }
        fn group(&self, system: usize) -> Option<Vec<u8>> {
            self.systems.borrow()[system].group.clone()
        }
        fn auto_ungroup(&self, system: usize) -> bool {
            self.systems.borrow()[system].auto_ungroup
        }
        fn bool_setting(&self, key: &[u8]) -> bool {
            self.calls.borrow_mut().push(format!("setting:{key:?}"));
            self.settings.get(key).copied().unwrap_or(false)
        }
        fn is_ui_mode_full(&self) -> bool {
            self.ui_full
        }
        fn load_empty_systems(&self) -> bool {
            self.load_empty
        }
        fn total_games(&self, system: usize) -> i32 {
            self.calls.borrow_mut().push(format!("count:{system}"));
            self.systems.borrow()[system].total_games
        }
        fn has_theme(&self, system: usize) -> bool {
            self.systems.borrow()[system].theme
        }
        fn system_count(&self) -> usize {
            self.systems.borrow().len()
        }
        fn system_at(&self, place: usize) -> usize {
            place
        }
        fn random(&self, count: usize) -> usize {
            self.calls.borrow_mut().push(format!("random:{count}"));
            self.random % count
        }
    }

    fn model(systems: Vec<System>) -> Model {
        Model {
            systems: RefCell::new(systems),
            settings: HashMap::new(),
            ui_full: true,
            load_empty: false,
            random: 0,
            calls: RefCell::new(Vec::new()),
        }
    }

    #[test]
    fn ungrouped_settings_are_lazy() {
        let mut host = model(vec![System {
            name: b"nes".to_vec(),
            group: Some(b"consoles".to_vec()),
            ..System::default()
        }]);
        host.settings.insert(b"consoles.ungroup".to_vec(), true);
        host.settings.insert(b"nes.ungroup".to_vec(), true);
        assert!(is_ungrouped(&host, 0));
        assert_eq!(host.calls.borrow().len(), 1);

        host.calls.borrow_mut().clear();
        host.settings.remove(b"consoles.ungroup".as_slice());
        assert!(is_ungrouped(&host, 0));
        assert_eq!(host.calls.borrow().len(), 2);

        host.settings.remove(b"nes.ungroup".as_slice());
        assert!(!is_ungrouped(&host, 0));

        let host = model(vec![System {
            name: b"nes".to_vec(),
            group: None,
            ..System::default()
        }]);
        assert!(!is_ungrouped(&host, 0));
        assert_eq!(host.calls.borrow().len(), 2);
    }

    #[test]
    fn group_children_and_parent_groups() {
        let mut host = model(vec![
            System {
                name: b"group".to_vec(),
                group_system: true,
                ..System::default()
            },
            System {
                name: b"child".to_vec(),
                group: Some(b"group".to_vec()),
                ..System::default()
            },
            System {
                name: b"auto".to_vec(),
                group: Some(b"group".to_vec()),
                auto_ungroup: true,
                ..System::default()
            },
            System {
                name: b"nogroup".to_vec(),
                group: None,
                ..System::default()
            },
        ]);
        assert!(is_group_child(&host, 1));
        assert!(!is_group_child(&host, 0));
        assert!(!is_group_child(&host, 2));
        assert!(!is_group_child(&host, 3));

        assert_eq!(parent_group(&host, 1), 0);
        assert_eq!(parent_group(&host, 0), 0);
        assert_eq!(parent_group(&host, 2), 2);
        assert_eq!(parent_group(&host, 3), 3);

        host.settings.insert(b"child.ungroup".to_vec(), true);
        assert!(!is_group_child(&host, 1));
        assert_eq!(parent_group(&host, 1), 1);

        host.settings.clear();
        host.settings.insert(b"group.ungroup".to_vec(), true);
        assert!(!is_group_child(&host, 1));
    }

    #[test]
    fn visible_systems_and_groups() {
        let mut host = model(vec![
            System {
                name: b"favorites".to_vec(),
                collection: true,
                ..System::default()
            },
            System {
                name: b"recent".to_vec(),
                collection: true,
                total_games: 0,
                ..System::default()
            },
            System {
                name: b"all".to_vec(),
                collection: true,
                total_games: 2,
                ..System::default()
            },
            System {
                name: b"child".to_vec(),
                group: Some(b"grp".to_vec()),
                total_games: 5,
                ..System::default()
            },
            System {
                name: b"empty".to_vec(),
                total_games: 0,
                ..System::default()
            },
            System {
                name: b"hidden".to_vec(),
                hidden: true,
                total_games: 5,
                ..System::default()
            },
        ]);
        host.ui_full = false;
        assert!(is_visible(&host, 0));
        assert!(!is_visible(&host, 1));
        assert!(is_visible(&host, 2));
        assert!(!is_visible(&host, 3));
        assert!(!is_visible(&host, 4));
        assert!(!is_visible(&host, 5));
        host.calls.borrow_mut().clear();
        host.load_empty = true;
        assert!(is_visible(&host, 4));
        assert!(!is_visible(&host, 5));
        assert!(!host.calls.borrow().iter().any(|c| c == "count:4"));
        host.ui_full = true;
        assert!(is_visible(&host, 1));
    }

    #[test]
    fn names_random_and_first_visible() {
        let host = model(vec![
            System {
                name: b"Arcade".to_vec(),
                game: false,
                ..System::default()
            },
            System {
                name: b"SNES".to_vec(),
                game: true,
                theme: true,
                total_games: 3,
                ..System::default()
            },
            System {
                name: b"megadrive".to_vec(),
                game: true,
                hidden: true,
                total_games: 3,
                ..System::default()
            },
            System {
                name: b"nes".to_vec(),
                game: true,
                theme: false,
                total_games: 3,
                ..System::default()
            },
        ]);
        assert_eq!(find_system(&host, b"snes"), Some(1));
        assert_eq!(find_system(&host, b"ARCADE"), Some(0));
        assert_eq!(find_system(&host, b"gone"), None);
        assert_eq!(first_visible_system(&host), Some(1));

        let mut host = model(vec![
            System {
                name: b"one".to_vec(),
                game: true,
                total_games: 1,
                ..System::default()
            },
            System {
                name: b"two".to_vec(),
                game: true,
                total_games: 1,
                ..System::default()
            },
        ]);
        host.random = 1;
        assert_eq!(random_system(&host), Some(1));
        assert_eq!(host.calls.borrow().last().unwrap(), "random:2");

        let host = model(vec![System {
            name: b"only".to_vec(),
            game: false,
            group: Some(b"grp".to_vec()),
            total_games: 1,
            ..System::default()
        }]);
        assert_eq!(random_system(&host), None);
        assert!(host.calls.borrow().is_empty());

        let host = model(vec![
            System {
                name: b"b".to_vec(),
                group: Some(b"g".to_vec()),
                ..System::default()
            },
            System {
                name: b"a".to_vec(),
                group: Some(b"g".to_vec()),
                ..System::default()
            },
            System {
                name: b"b".to_vec(),
                group: Some(b"g".to_vec()),
                ..System::default()
            },
            System {
                name: b"none".to_vec(),
                group: None,
                ..System::default()
            },
        ]);
        let names = group_child_names(&host, b"g");
        assert_eq!(names, vec![b"b".to_vec(), b"a".to_vec()]);
        assert!(group_child_names(&host, b"none").is_empty());
        host.systems.borrow_mut()[0].group = Some(b"g\0".to_vec());
        host.systems.borrow_mut()[2].group = Some(b"g\0".to_vec());
        assert_eq!(group_child_names(&host, b"g"), vec![b"a".to_vec()]);
    }
}
