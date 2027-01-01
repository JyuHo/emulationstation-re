//! The decisions of `SaveState::setupSaveState`, `SaveState::onGameEnded` and `SaveState::copyToSlot`: the slot and
//! emulator options of the command, the automatic state backup, the copy to the next slot, its checksum, and the
//! renumbering when a game ends. The host keeps the files, the repository and the `SaveState` objects.

use crate::state_layouts::{self, Start};

/// What the decisions need from the host. Handles are opaque; the host performs every file operation.
pub trait Host {
    type Node: Copy + Eq;

    fn has_config(&self, state: Self::Node) -> bool;
    fn config_incremental(&self, state: Self::Node) -> bool;
    fn config_is_active(&self, state: Self::Node, game: Self::Node) -> bool;
    fn config_emulator(&self, state: Self::Node) -> Vec<u8>;
    fn config_core(&self, state: Self::Node) -> Vec<u8>;
    fn slot(&self, state: Self::Node) -> i32;
    fn ra_commands(&self, state: Self::Node) -> bool;
    fn file_name(&self, state: Self::Node) -> Vec<u8>;
    fn screenshot(&self, state: Self::Node) -> Vec<u8>;
    fn new_slot_file(&self, state: Self::Node) -> Vec<u8>;
    fn new_slot_checksum(&self, state: Self::Node) -> Vec<u8>;
    fn auto_file_backup(&self, state: Self::Node) -> Vec<u8>;
    fn auto_image_backup(&self, state: Self::Node) -> Vec<u8>;
    fn set_new_slot_file(&self, state: Self::Node, path: &[u8]);
    fn set_new_slot_checksum(&self, state: Self::Node, checksum: &[u8]);
    fn set_auto_file_backup(&self, state: Self::Node, path: &[u8]);
    fn set_auto_image_backup(&self, state: Self::Node, path: &[u8]);

    fn repository_supports_incremental(&self, game: Self::Node) -> bool;
    fn next_free_slot(&self, state: Self::Node, game: Self::Node) -> i32;
    fn increments(&self) -> bool;
    fn uses_current_slot(&self) -> bool;
    fn renumber_slots(&self, game: Self::Node, state: Self::Node);
    fn state_filename(&self, state: Self::Node, slot: i32, full_path: bool, image: bool)
        -> Vec<u8>;

    fn exists(&self, path: &[u8]) -> bool;
    fn remove_file(&self, path: &[u8]);
    fn rename_file(&self, from: &[u8], to: &[u8]);
    fn copy_file(&self, from: &[u8], to: &[u8]) -> bool;
    fn md5(&self, path: &[u8]) -> Vec<u8>;
}

fn with_suffix(path: &[u8], suffix: &[u8]) -> Vec<u8> {
    [path, suffix].concat()
}

/// `SaveState::setupSaveState`: the command with the options of the state, and the automatic state backup and copy
/// to the next free slot of RetroArch. A missing game returns the command unchanged without asking anything.
pub fn setup<H: Host>(host: &H, state: H::Node, game: Option<H::Node>, command: &[u8]) -> Vec<u8> {
    let Some(game) = game else {
        return command.to_vec();
    };

    let supports_incremental = if host.has_config(state) {
        host.config_incremental(state)
    } else {
        host.repository_supports_incremental(game)
    };
    let next_slot = host.next_free_slot(state, game);
    let file_name = host.file_name(state);
    let slot = host.slot(state);
    let is_retroarch = host.ra_commands(state);
    let increments = host.increments();
    let uses_current_slot = host.uses_current_slot();

    let mut emulator = None;
    if slot >= -1 && host.has_config(state) {
        // As in the old condition, the active configuration is asked before the RetroArch commands are tested.
        if !host.config_is_active(state, game) && !is_retroarch {
            emulator = Some((host.config_emulator(state), host.config_core(state)));
        }
    }

    let start = Start {
        slot,
        next_slot,
        file: &file_name,
        emulator: emulator
            .as_ref()
            .map(|(emulator, core)| (emulator.as_slice(), core.as_slice())),
        is_retroarch,
        can_increment: supports_incremental,
        increments,
        uses_current_slot,
    };
    let command = state_layouts::command(command, &start);
    let incremental_save_states = increments && supports_incremental;

    if slot != -1 && slot != -99 && is_retroarch {
        let auto_filename = host.state_filename(state, -1, true, false);
        if host.exists(&auto_filename) {
            let backup = with_suffix(&auto_filename, b".bak");
            host.remove_file(&backup);
            host.rename_file(&auto_filename, &backup);
        }

        let auto_image = with_suffix(&auto_filename, b".png");
        if host.exists(&auto_image) {
            let backup = with_suffix(&auto_image, b".bak");
            host.remove_file(&backup);
            host.rename_file(&auto_image, &backup);
        }

        host.set_auto_image_backup(state, &auto_image);
        host.set_auto_file_backup(state, &auto_filename);

        if !file_name.is_empty() {
            let _ = host.copy_file(&file_name, &auto_filename);

            // The slot 1 after this one is the slot to write, without wrapping around at the end of an int.
            let slot_is_next = i64::from(slot) + 1 != i64::from(next_slot);
            if incremental_save_states && next_slot >= 0 && slot_is_next {
                let new_slot_file = host.state_filename(state, next_slot, true, false);
                host.set_new_slot_file(state, &new_slot_file);
                host.remove_file(&new_slot_file);
                if host.copy_file(&file_name, &new_slot_file) {
                    let checksum = host.md5(&file_name);
                    host.set_new_slot_checksum(state, &checksum);
                }
            }
        }
    }

    command
}

/// `SaveState::onGameEnded`: the checks that the backup files were not changed, and the renumbering of the states of
/// an incremental layout. A RetroArch state without a positive slot stops before the renumbering, as the old return.
pub fn ended<H: Host>(host: &H, state: H::Node, game: H::Node) {
    if host.ra_commands(state) {
        if host.slot(state) < 0 {
            return;
        }

        let checksum = host.new_slot_checksum(state);
        if !checksum.is_empty() {
            let path = host.new_slot_file(state);
            if host.exists(&path) && host.md5(&path) == checksum {
                host.remove_file(&path);
            }
        }

        let auto_file = host.auto_file_backup(state);
        if !auto_file.is_empty() {
            host.remove_file(&auto_file);
            host.rename_file(&with_suffix(&auto_file, b".bak"), &auto_file);
        }

        let auto_image = host.auto_image_backup(state);
        if !auto_image.is_empty() {
            host.remove_file(&auto_image);
            host.rename_file(&with_suffix(&auto_image, b".bak"), &auto_image);
        }
    }

    if host.has_config(state) && host.config_incremental(state) {
        host.renumber_slots(game, state);
    }
}

/// `SaveState::copyToSlot`: whether a state was copied or moved to another slot. The return values of the file calls
/// are not checked, as in the old code: only a negative slot or a missing source state gives false.
pub fn copy_to_slot<H: Host>(host: &H, state: H::Node, slot: i32, move_it: bool) -> bool {
    if slot < 0 {
        return false;
    }

    let file_name = host.file_name(state);
    if !host.exists(&file_name) {
        return false;
    }

    let dest_state = host.state_filename(state, slot, true, false);
    let dest_image = host.state_filename(state, slot, true, true);

    if move_it {
        host.rename_file(&file_name, &dest_state);
        let screenshot = host.screenshot(state);
        if !screenshot.is_empty() {
            host.rename_file(&screenshot, &dest_image);
        }
    } else {
        let _ = host.copy_file(&file_name, &dest_state);
        let screenshot = host.screenshot(state);
        if !screenshot.is_empty() {
            let _ = host.copy_file(&screenshot, &dest_image);
        }
    }

    true
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    use std::collections::{HashMap, HashSet};

    #[derive(Clone)]
    struct Config {
        incremental: bool,
        active: bool,
        emulator: Vec<u8>,
        core: Vec<u8>,
    }

    struct State {
        config: Option<Config>,
        slot: i32,
        racommands: bool,
        file_name: Vec<u8>,
        screenshot: Vec<u8>,
        new_slot_file: Vec<u8>,
        new_slot_checksum: Vec<u8>,
        auto_file_backup: Vec<u8>,
        auto_image_backup: Vec<u8>,
    }

    struct Mock {
        states: RefCell<Vec<State>>,
        files: RefCell<HashMap<Vec<u8>, Vec<u8>>>,
        fail_copy_to: RefCell<HashSet<Vec<u8>>>,
        ops: RefCell<Vec<String>>,
        next_free_slot: Cell<i32>,
        repository_incremental: bool,
        increments: bool,
        uses_current_slot: bool,
        repository_calls: Cell<usize>,
        active_calls: Cell<usize>,
        renumber_calls: Cell<usize>,
        md5_calls: Cell<usize>,
    }

    impl Mock {
        fn new(state: State) -> Self {
            Mock {
                states: RefCell::new(vec![state]),
                files: RefCell::new(HashMap::new()),
                fail_copy_to: RefCell::new(HashSet::new()),
                ops: RefCell::new(Vec::new()),
                next_free_slot: Cell::new(4),
                repository_incremental: false,
                increments: true,
                uses_current_slot: false,
                repository_calls: Cell::new(0),
                active_calls: Cell::new(0),
                renumber_calls: Cell::new(0),
                md5_calls: Cell::new(0),
            }
        }

        fn state() -> State {
            State {
                config: Some(Config {
                    incremental: true,
                    active: true,
                    emulator: b"pcsx2".to_vec(),
                    core: b"core".to_vec(),
                }),
                slot: 2,
                racommands: true,
                file_name: b"state/path".to_vec(),
                screenshot: Vec::new(),
                new_slot_file: Vec::new(),
                new_slot_checksum: Vec::new(),
                auto_file_backup: Vec::new(),
                auto_image_backup: Vec::new(),
            }
        }

        fn push(&self, op: String) {
            self.ops.borrow_mut().push(op);
        }
    }

    impl Host for Mock {
        type Node = usize;

        fn has_config(&self, state: usize) -> bool {
            self.states.borrow()[state].config.is_some()
        }

        fn config_incremental(&self, state: usize) -> bool {
            self.states.borrow()[state]
                .config
                .as_ref()
                .is_some_and(|config| config.incremental)
        }

        fn config_is_active(&self, state: usize, _: usize) -> bool {
            self.active_calls.set(self.active_calls.get() + 1);
            self.states.borrow()[state]
                .config
                .as_ref()
                .is_some_and(|config| config.active)
        }

        fn config_emulator(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state]
                .config
                .as_ref()
                .map_or_else(Vec::new, |config| config.emulator.clone())
        }

        fn config_core(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state]
                .config
                .as_ref()
                .map_or_else(Vec::new, |config| config.core.clone())
        }

        fn slot(&self, state: usize) -> i32 {
            self.states.borrow()[state].slot
        }

        fn ra_commands(&self, state: usize) -> bool {
            self.states.borrow()[state].racommands
        }

        fn file_name(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state].file_name.clone()
        }

        fn screenshot(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state].screenshot.clone()
        }

        fn new_slot_file(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state].new_slot_file.clone()
        }

        fn new_slot_checksum(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state].new_slot_checksum.clone()
        }

        fn auto_file_backup(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state].auto_file_backup.clone()
        }

        fn auto_image_backup(&self, state: usize) -> Vec<u8> {
            self.states.borrow()[state].auto_image_backup.clone()
        }

        fn set_new_slot_file(&self, state: usize, path: &[u8]) {
            self.push(format!(
                "set_new_slot_file:{}",
                String::from_utf8_lossy(path)
            ));
            self.states.borrow_mut()[state].new_slot_file = path.to_vec();
        }

        fn set_new_slot_checksum(&self, state: usize, checksum: &[u8]) {
            self.push(format!(
                "set_checksum:{}",
                String::from_utf8_lossy(checksum)
            ));
            self.states.borrow_mut()[state].new_slot_checksum = checksum.to_vec();
        }

        fn set_auto_file_backup(&self, state: usize, path: &[u8]) {
            self.push(format!("set_auto_file:{}", String::from_utf8_lossy(path)));
            self.states.borrow_mut()[state].auto_file_backup = path.to_vec();
        }

        fn set_auto_image_backup(&self, state: usize, path: &[u8]) {
            self.push(format!("set_auto_image:{}", String::from_utf8_lossy(path)));
            self.states.borrow_mut()[state].auto_image_backup = path.to_vec();
        }

        fn repository_supports_incremental(&self, _: usize) -> bool {
            self.repository_calls.set(self.repository_calls.get() + 1);
            self.repository_incremental
        }

        fn next_free_slot(&self, _: usize, _: usize) -> i32 {
            let slot = self.next_free_slot.get();
            self.push(format!("next_slot:{slot}"));
            slot
        }

        fn increments(&self) -> bool {
            self.increments
        }

        fn uses_current_slot(&self) -> bool {
            self.uses_current_slot
        }

        fn renumber_slots(&self, _: usize, _: usize) {
            self.renumber_calls.set(self.renumber_calls.get() + 1);
        }

        fn state_filename(&self, _: usize, slot: i32, full_path: bool, image: bool) -> Vec<u8> {
            format!(
                "{}{}{slot}",
                if image { "I" } else { "S" },
                if full_path { "F" } else { "R" }
            )
            .into_bytes()
        }

        fn exists(&self, path: &[u8]) -> bool {
            self.push(format!("exists:{}", String::from_utf8_lossy(path)));
            self.files.borrow().contains_key(path)
        }

        fn remove_file(&self, path: &[u8]) {
            self.push(format!("remove:{}", String::from_utf8_lossy(path)));
            self.files.borrow_mut().remove(path);
        }

        fn rename_file(&self, from: &[u8], to: &[u8]) {
            self.push(format!(
                "rename:{}:{}",
                String::from_utf8_lossy(from),
                String::from_utf8_lossy(to)
            ));
            let mut files = self.files.borrow_mut();
            if let Some(content) = files.remove(from) {
                files.insert(to.to_vec(), content);
            }
        }

        fn copy_file(&self, from: &[u8], to: &[u8]) -> bool {
            self.push(format!(
                "copy:{}:{}",
                String::from_utf8_lossy(from),
                String::from_utf8_lossy(to)
            ));
            if self.fail_copy_to.borrow().contains(to) {
                return false;
            }
            let mut files = self.files.borrow_mut();
            let Some(content) = files.get(from).cloned() else {
                return false;
            };
            files.insert(to.to_vec(), content);
            true
        }

        fn md5(&self, path: &[u8]) -> Vec<u8> {
            self.md5_calls.set(self.md5_calls.get() + 1);
            self.push(format!("md5:{}", String::from_utf8_lossy(path)));
            self.files.borrow().get(path).cloned().unwrap_or_default()
        }
    }

    #[test]
    fn setup_without_game_keeps_the_command() {
        let mock = Mock::new(Mock::state());
        let command = b"run\0\xff -rom x";
        assert_eq!(setup(&mock, 0, None, command), command);
        assert!(mock.ops.borrow().is_empty());
        assert_eq!(mock.repository_calls.get(), 0);
        assert_eq!(mock.active_calls.get(), 0);
    }

    #[test]
    fn setup_retroarch_backs_up_and_copies() {
        let mock = Mock::new(Mock::state());
        mock.next_free_slot.set(4);
        mock.files
            .borrow_mut()
            .insert(b"state/path".to_vec(), b"SUM".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"SF-1".to_vec(), b"old".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"SF-1.png".to_vec(), b"oldimg".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"SF-1.bak".to_vec(), b"stale".to_vec());
        let command = setup(&mock, 0, Some(0), b"run -emulator x -core y -rom z");
        assert_eq!(
            String::from_utf8(command).unwrap(),
            "run -emulator x -core y -rom z -state_slot 4 -autosave 1"
        );
        let state = &mock.states.borrow()[0];
        assert_eq!(state.auto_file_backup, b"SF-1");
        assert_eq!(state.auto_image_backup, b"SF-1.png");
        assert_eq!(state.new_slot_file, b"SF4");
        assert_eq!(state.new_slot_checksum, b"SUM");
        let files = mock.files.borrow();
        assert_eq!(files.get(&b"SF-1.bak".to_vec()).unwrap(), b"old");
        assert_eq!(files.get(&b"SF-1.png.bak".to_vec()).unwrap(), b"oldimg");
        assert_eq!(files.get(&b"SF-1".to_vec()).unwrap(), b"SUM");
        assert_eq!(files.get(&b"SF4".to_vec()).unwrap(), b"SUM");
        // The stale .bak was removed before the rename, so only the old content is kept.
        let ops = mock.ops.borrow().join("|");
        assert_eq!(
            ops,
            "next_slot:4|exists:SF-1|remove:SF-1.bak|rename:SF-1:SF-1.bak|exists:SF-1.png|remove:SF-1.png.bak|rename:SF-1.png:SF-1.png.bak|set_auto_image:SF-1.png|set_auto_file:SF-1|copy:state/path:SF-1|set_new_slot_file:SF4|remove:SF4|copy:state/path:SF4|md5:state/path|set_checksum:SUM"
        );
    }

    #[test]
    fn setup_changes_the_emulator_only_when_the_config_is_other() {
        let mock = Mock::new(Mock::state());
        {
            let state = &mut mock.states.borrow_mut()[0];
            state.config = Some(Config {
                incremental: true,
                active: false,
                emulator: b"pcsx2".to_vec(),
                core: b"core".to_vec(),
            });
            state.slot = -1;
            state.racommands = false;
            state.file_name.clear();
        }
        let command = setup(&mock, 0, Some(0), b"run -emulator old -core oldcore -rom x");
        assert_eq!(
            String::from_utf8(command).unwrap(),
            "run -emulator pcsx2 -core core -rom x -autosave 1 -state_slot 4"
        );
        assert_eq!(mock.repository_calls.get(), 0);
        assert_eq!(mock.active_calls.get(), 1);

        // An active config does not change the command.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].slot = -1;
        mock.states.borrow_mut()[0].racommands = false;
        mock.states.borrow_mut()[0].file_name.clear();
        let command = setup(&mock, 0, Some(0), b"run -emulator old -core oldcore -rom x");
        assert_eq!(
            String::from_utf8(command).unwrap(),
            "run -emulator old -core oldcore -rom x -autosave 1 -state_slot 4"
        );

        // A RetroArch state with a negative slot does not change the emulator, even with an active config check.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].slot = -1;
        mock.states.borrow_mut()[0].racommands = true;
        mock.states.borrow_mut()[0].file_name.clear();
        let command = setup(&mock, 0, Some(0), b"run -emulator old -core oldcore -rom x");
        assert_eq!(
            String::from_utf8(command).unwrap(),
            "run -emulator old -core oldcore -rom x -autosave 1 -state_slot 4"
        );
        assert_eq!(mock.active_calls.get(), 1);

        // A state without a slot (NO_SLOT) does not ask the config nor change it.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].slot = -99;
        mock.states.borrow_mut()[0].racommands = false;
        mock.states.borrow_mut()[0].file_name.clear();
        mock.next_free_slot.set(-2);
        let command = setup(&mock, 0, Some(0), b"run -emulator old -core oldcore -rom x");
        assert_eq!(
            String::from_utf8(command).unwrap(),
            "run -emulator old -core oldcore -rom x"
        );
        assert_eq!(mock.active_calls.get(), 0);
    }

    #[test]
    fn setup_incremental_and_next_slot_rules() {
        // A config with incremental false overrides the repository and does not count as incremental.
        let mut mock = Mock::new(Mock::state());
        mock.repository_incremental = true;
        mock.states.borrow_mut()[0]
            .config
            .as_mut()
            .unwrap()
            .incremental = false;
        let _ = setup(&mock, 0, Some(0), b"run");
        assert_eq!(mock.repository_calls.get(), 0);
        let state = &mock.states.borrow()[0];
        assert_eq!(state.auto_file_backup, b"SF-1");
        assert!(state.new_slot_file.is_empty());

        // Without a config, the repository decides. No increment setting disables the copy to the next slot.
        let mut mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].config = None;
        mock.repository_incremental = true;
        mock.increments = false;
        mock.uses_current_slot = true;
        let command = setup(&mock, 0, Some(0), b"run");
        assert_eq!(
            String::from_utf8(command).unwrap(),
            "run -state_slot 2 -autosave 1"
        );
        assert_eq!(mock.repository_calls.get(), 1);
        assert!(mock.states.borrow()[0].new_slot_file.is_empty());
        assert!(mock.ops.borrow().iter().all(|op| !op.contains("SF4")));

        // usesCurrentSlot changes the NO_SLOT command but not the copy condition.
        let mut mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].config = None;
        mock.states.borrow_mut()[0].slot = -99;
        mock.states.borrow_mut()[0].racommands = false;
        mock.repository_incremental = true;
        mock.uses_current_slot = true;
        let command = setup(&mock, 0, Some(0), b"run");
        assert_eq!(String::from_utf8(command).unwrap(), "run");

        // The slot 1 after the current one is not copied twice.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].slot = 3;
        let _ = setup(&mock, 0, Some(0), b"run");
        assert!(mock.states.borrow()[0].new_slot_file.is_empty());
        assert!(mock.ops.borrow().iter().all(|op| !op.contains("SF4")));

        // A negative next slot is not copied either.
        let mock = Mock::new(Mock::state());
        mock.next_free_slot.set(-99);
        let _ = setup(&mock, 0, Some(0), b"run");
        assert!(mock.states.borrow()[0].new_slot_file.is_empty());

        // A failed copy leaves the previous checksum and does not ask its MD5.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].new_slot_checksum = b"OLD".to_vec();
        mock.files
            .borrow_mut()
            .insert(b"state/path".to_vec(), b"SUM".to_vec());
        mock.fail_copy_to.borrow_mut().insert(b"SF4".to_vec());
        let _ = setup(&mock, 0, Some(0), b"run");
        assert_eq!(mock.states.borrow()[0].new_slot_file, b"SF4");
        assert_eq!(mock.states.borrow()[0].new_slot_checksum, b"OLD");
        assert_eq!(mock.md5_calls.get(), 0);
        assert!(!mock.files.borrow().contains_key(&b"SF4".to_vec()));
    }

    #[test]
    fn setup_without_file_or_existing_auto_state() {
        // No state file: the auto files are still renamed and their names remembered, but nothing is copied.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].file_name.clear();
        mock.files
            .borrow_mut()
            .insert(b"SF-1".to_vec(), b"old".to_vec());
        let _ = setup(&mock, 0, Some(0), b"run");
        let state = &mock.states.borrow()[0];
        assert_eq!(state.auto_file_backup, b"SF-1");
        assert_eq!(state.auto_image_backup, b"SF-1.png");
        assert!(state.new_slot_file.is_empty());
        assert_eq!(
            mock.files.borrow().get(&b"SF-1.bak".to_vec()).unwrap(),
            b"old"
        );
        assert!(!mock.ops.borrow().iter().any(|op| op.starts_with("copy:")));

        // No existing automatic state: no remove nor rename, but the backup names are still remembered.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].file_name.clear();
        mock.files
            .borrow_mut()
            .insert(b"state/path".to_vec(), b"SUM".to_vec());
        let _ = setup(&mock, 0, Some(0), b"run");
        let state = &mock.states.borrow()[0];
        assert_eq!(state.auto_file_backup, b"SF-1");
        assert_eq!(state.auto_image_backup, b"SF-1.png");
        assert!(!mock.ops.borrow().iter().any(|op| op.starts_with("rename:")));
    }

    #[test]
    fn ended_cleans_up_and_renumbers() {
        let mock = Mock::new(Mock::state());
        {
            let state = &mut mock.states.borrow_mut()[0];
            state.new_slot_file = b"SF4".to_vec();
            state.new_slot_checksum = b"SUM".to_vec();
            state.auto_file_backup = b"auto".to_vec();
            state.auto_image_backup = b"auto.png".to_vec();
        }
        mock.files
            .borrow_mut()
            .insert(b"SF4".to_vec(), b"SUM".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"auto".to_vec(), b"new".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"auto.bak".to_vec(), b"old".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"auto.png".to_vec(), b"new".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"auto.png.bak".to_vec(), b"old".to_vec());
        ended(&mock, 0, 0);
        assert_eq!(mock.renumber_calls.get(), 1);
        let ops = mock.ops.borrow().join("|");
        assert_eq!(
            ops,
            "exists:SF4|md5:SF4|remove:SF4|remove:auto|rename:auto.bak:auto|remove:auto.png|rename:auto.png.bak:auto.png"
        );
        let files = mock.files.borrow();
        assert!(!files.contains_key(&b"SF4".to_vec()));
        assert_eq!(files.get(&b"auto".to_vec()).unwrap(), b"old");
        assert_eq!(files.get(&b"auto.png".to_vec()).unwrap(), b"old");

        // Changed checksum: the new slot file stays.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].new_slot_file = b"SF4".to_vec();
        mock.states.borrow_mut()[0].new_slot_checksum = b"OLD".to_vec();
        mock.files
            .borrow_mut()
            .insert(b"SF4".to_vec(), b"NEW".to_vec());
        ended(&mock, 0, 0);
        assert!(mock.files.borrow().contains_key(&b"SF4".to_vec()));
        assert!(mock
            .ops
            .borrow()
            .iter()
            .all(|op| !op.starts_with("remove:")));

        // Empty checksum: neither exists nor md5 is asked.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].new_slot_file = b"SF4".to_vec();
        ended(&mock, 0, 0);
        assert!(mock.ops.borrow().is_empty());
        assert_eq!(mock.renumber_calls.get(), 1);

        // A missing new slot file is not hashed.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].new_slot_checksum = b"SUM".to_vec();
        mock.states.borrow_mut()[0].new_slot_file = b"SF4".to_vec();
        ended(&mock, 0, 0);
        assert_eq!(mock.md5_calls.get(), 0);

        // Backup names empty: no file call.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].config = None;
        ended(&mock, 0, 0);
        assert!(mock.ops.borrow().is_empty());
        assert_eq!(mock.renumber_calls.get(), 0);

        // Config not incremental: no renumber.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0]
            .config
            .as_mut()
            .unwrap()
            .incremental = false;
        ended(&mock, 0, 0);
        assert_eq!(mock.renumber_calls.get(), 0);
    }

    #[test]
    fn ended_returns_early_for_retroarch_without_a_slot() {
        for slot in [-99, -1] {
            let mock = Mock::new(Mock::state());
            {
                let state = &mut mock.states.borrow_mut()[0];
                state.slot = slot;
                state.new_slot_file = b"SF4".to_vec();
                state.new_slot_checksum = b"SUM".to_vec();
                state.auto_file_backup = b"auto".to_vec();
            }
            ended(&mock, 0, 0);
            assert!(mock.ops.borrow().is_empty(), "slot {slot}");
            // The early return also skips the renumbering, even with an incremental config.
            assert_eq!(mock.renumber_calls.get(), 0, "slot {slot}");

            // Without RetroArch commands, the same slot still renumbers the incremental config.
            let mock = Mock::new(Mock::state());
            mock.states.borrow_mut()[0].slot = slot;
            mock.states.borrow_mut()[0].racommands = false;
            ended(&mock, 0, 0);
            assert!(mock.ops.borrow().is_empty(), "slot {slot}");
            assert_eq!(mock.renumber_calls.get(), 1, "slot {slot}");
        }
    }

    #[test]
    fn copy_to_slot_moves_or_copies_with_its_screenshot() {
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].file_name = b"source".to_vec();
        mock.states.borrow_mut()[0].screenshot = b"shot".to_vec();
        mock.files
            .borrow_mut()
            .insert(b"source".to_vec(), b"data".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"shot".to_vec(), b"png".to_vec());
        assert!(copy_to_slot(&mock, 0, 7, false));
        assert_eq!(
            mock.ops.borrow().join("|"),
            "exists:source|copy:source:SF7|copy:shot:IF7"
        );
        assert_eq!(mock.files.borrow().get(&b"SF7".to_vec()).unwrap(), b"data");
        assert_eq!(mock.files.borrow().get(&b"IF7".to_vec()).unwrap(), b"png");
        assert!(mock.files.borrow().contains_key(&b"source".to_vec()));

        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].file_name = b"source".to_vec();
        mock.states.borrow_mut()[0].screenshot = b"shot".to_vec();
        mock.files
            .borrow_mut()
            .insert(b"source".to_vec(), b"data".to_vec());
        mock.files
            .borrow_mut()
            .insert(b"shot".to_vec(), b"png".to_vec());
        assert!(copy_to_slot(&mock, 0, 7, true));
        assert_eq!(
            mock.ops.borrow().join("|"),
            "exists:source|rename:source:SF7|rename:shot:IF7"
        );
        assert!(!mock.files.borrow().contains_key(&b"source".to_vec()));
        assert!(!mock.files.borrow().contains_key(&b"shot".to_vec()));

        // Without a screenshot, only the state file is moved.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].file_name = b"source".to_vec();
        mock.files
            .borrow_mut()
            .insert(b"source".to_vec(), b"data".to_vec());
        assert!(copy_to_slot(&mock, 0, 7, false));
        assert_eq!(mock.ops.borrow().join("|"), "exists:source|copy:source:SF7");

        // A negative slot is refused without asking anything; a missing source is refused after exists.
        let mock = Mock::new(Mock::state());
        assert!(!copy_to_slot(&mock, 0, -1, false));
        assert!(mock.ops.borrow().is_empty());
        assert!(!copy_to_slot(&mock, 0, 7, false));
        assert_eq!(mock.ops.borrow().join("|"), "exists:state/path");

        // Failed file calls are ignored: the answer is still true.
        let mock = Mock::new(Mock::state());
        mock.states.borrow_mut()[0].file_name = b"source".to_vec();
        mock.files
            .borrow_mut()
            .insert(b"source".to_vec(), b"data".to_vec());
        mock.fail_copy_to.borrow_mut().insert(b"SF7".to_vec());
        assert!(copy_to_slot(&mock, 0, 7, false));
        assert!(!mock.files.borrow().contains_key(&b"SF7".to_vec()));
    }
}
