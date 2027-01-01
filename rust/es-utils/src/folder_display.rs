//! What `FolderData::getChildrenListToDisplay` and `findChildrenListToDisplayAtCursor` show: the children that pass
//! the view filters, the unique games of folders, the scores of a search, the rules of the sort, and the walk to the
//! folder of a cursor. The host keeps the `FolderData`, the filter index and `FileSorts`.

use crate::folder_view::Filter;

/// What the rules need from the objects of the host. Handles are opaque.
pub trait Host {
    type Node: Copy + Eq;

    // Objects
    fn system(&self, folder: Self::Node) -> Option<Self::Node>;
    fn source(&self, file: Self::Node) -> Option<Self::Node>;
    fn view_system(&self, system: Self::Node) -> Option<Self::Node>;
    fn is_game(&self, file: Self::Node) -> bool;
    fn is_folder(&self, file: Self::Node) -> bool;
    fn is_virtual_storage(&self, folder: Self::Node) -> bool;
    fn hidden(&self, file: Self::Node) -> bool;
    fn kid_game(&self, file: Self::Node) -> bool;
    fn child_count(&self, folder: Self::Node) -> usize;
    fn file_name(&self, file: Self::Node) -> Vec<u8>;
    fn unique_game(&self, folder: Self::Node) -> Option<Self::Node>;

    // Systems and settings
    fn system_name(&self, system: Self::Node) -> Vec<u8>;
    fn folder_view_mode(&self, system: Self::Node) -> Vec<u8>;
    fn is_game_system(&self, system: Self::Node) -> bool;
    fn is_collection(&self, system: Self::Node) -> bool;
    fn is_group_child(&self, system: Self::Node) -> bool;
    fn system_show_hidden(&self, system: Self::Node) -> Vec<u8>;
    fn system_hidden_extensions(&self, system: Self::Node) -> Vec<u8>;
    fn show_favorites_first(&self, system: Self::Node) -> bool;
    fn show_hidden_files(&self) -> bool;
    fn force_disable_filters(&self) -> bool;
    fn show_folders_first(&self) -> bool;
    fn is_kiosk(&self) -> bool;
    fn is_kid(&self) -> bool;

    // Lists of the folder and its filter index
    fn items(
        &self,
        folder: Self::Node,
        flat: bool,
        view_system: Option<Self::Node>,
    ) -> Vec<Self::Node>;
    /// For each item, whether its source file is hidden by a version group.
    fn hidden_versions(&self, items: &[Self::Node], is_collection: bool) -> Vec<bool>;
    fn index(&self, system: Self::Node) -> Option<Self::Node>;
    fn index_is_filtered(&self, index: Self::Node) -> bool;
    fn index_score(&self, index: Self::Node, file: Self::Node) -> i32;
    fn index_has_relevancy(&self, index: Self::Node) -> bool;
}

/// What `FolderData::getChildrenListToDisplay` asks from the sort (`FileSorts::Rules`).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Rules {
    pub use_scores: bool,
    pub folders_first: bool,
    pub favorites_first: bool,
}

/// The items to display before sorting, the scores of the search, and the rules of the sort.
#[derive(Clone, Debug, PartialEq)]
pub struct Listed<Node> {
    pub items: Vec<Node>,
    pub scores: Vec<(Node, i32)>,
    pub rules: Rules,
}

/// Filters the children of a folder for the current view, keeping the scores of a filtered search. A missing system
/// gives nothing rather than failing, as the old code would have dereferenced a null pointer.
pub fn display<H: Host>(host: &H, folder: H::Node) -> Listed<H::Node> {
    let Some(system) = host.system(folder) else {
        return Listed {
            items: Vec::new(),
            scores: Vec::new(),
            rules: Rules::default(),
        };
    };

    let show_folders_mode = host.folder_view_mode(system);
    let scoped_hidden = host.system_show_hidden(system);
    let is_game_system = host.is_game_system(system);
    let is_collection = host.is_collection(system);
    let hidden_extensions = if is_game_system && !is_collection {
        host.system_hidden_extensions(system)
    } else {
        Vec::new()
    };
    let filter = Filter::for_view(
        host.show_hidden_files(),
        &scoped_hidden,
        host.force_disable_filters(),
        host.is_kiosk(),
        host.is_kid(),
        is_game_system,
        is_collection,
        &hidden_extensions,
    );

    let view = host.view_system(system);
    let mut index = view.and_then(|view| host.index(view));
    if let Some(found) = index {
        if !host.index_is_filtered(found) {
            index = None;
        }
    }

    let flat = show_folders_mode == b"never";
    let items = host.items(folder, flat, view);
    let hidden_versions = host.hidden_versions(&items, is_collection);
    let refactor_unique_game_folders = show_folders_mode == b"having multiple games";

    let mut listed = Vec::new();
    let mut scores = Vec::new();
    for (place, item) in items.iter().copied().enumerate() {
        let is_game = host.is_game(item);
        if filter.hides_view(
            host.hidden(item),
            is_game && host.kid_game(item),
            is_game,
            &host.file_name(item),
        ) {
            continue;
        }

        if is_game && hidden_versions.get(place).copied().unwrap_or(false) {
            continue;
        }

        if let Some(found) = index {
            let score = host.index_score(found, item);
            if score == 0 {
                continue;
            }
            scores.push((item, score));
        }

        if host.is_folder(item) && refactor_unique_game_folders {
            if host.child_count(item) == 0 {
                continue;
            }

            if host.is_virtual_storage(item) {
                let windows_installers = host
                    .source(item)
                    .and_then(|source| host.system(source))
                    .is_some_and(|source_system| {
                        host.is_group_child(source_system)
                            && host.system_name(source_system) == b"windows_installers"
                    });
                if windows_installers {
                    listed.push(item);
                    continue;
                }
            }

            if let Some(game) = host.unique_game(item) {
                if let Some(found) = index {
                    if host.index_score(found, game) == 0 {
                        continue;
                    }
                }

                if filter.hides_view(
                    host.hidden(game),
                    host.kid_game(game),
                    true,
                    &host.file_name(game),
                ) {
                    continue;
                }

                listed.push(game);
                continue;
            }
        }

        listed.push(item);
    }

    let rules = match index {
        Some(found) if host.index_has_relevancy(found) => Rules {
            use_scores: true,
            folders_first: false,
            favorites_first: false,
        },
        _ => Rules {
            use_scores: false,
            folders_first: host.show_folders_first(),
            favorites_first: host.show_favorites_first(system),
        },
    };

    Listed {
        items: listed,
        scores,
        rules,
    }
}

/// What the recursive search of a cursor needs: the displayed children of a folder, and the stack of the caller.
pub trait CursorHost {
    type Node: Copy + Eq;

    fn is_folder(&self, file: Self::Node) -> bool;
    /// The children of a folder after filtering and sorting (`FolderData::getChildrenListToDisplay`).
    fn displayed_children(&self, folder: Self::Node) -> Vec<Self::Node>;
    fn stack_push(&self, folder: Self::Node);
    fn stack_pop(&self);
    fn stack_empty(&self) -> bool;
}

/// `FolderData::findChildrenListToDisplayAtCursor`: the list of the folder that holds the cursor, or of the first
/// folder whose children hold it, then of the siblings around it. `None` when the walk started from a nested stack
/// and found nothing, as the old method returned a null pointer. The stack keeps what the old code left in it.
pub fn find_at_cursor<H: CursorHost>(
    host: &H,
    folder: H::Node,
    to_find: H::Node,
) -> Option<Vec<H::Node>> {
    let items = host.displayed_children(folder);

    if items.iter().any(|item| *item == to_find) {
        return Some(items);
    }

    for item in &items {
        if !host.is_folder(*item) {
            continue;
        }

        host.stack_push(*item);

        if let Some(found) = find_at_cursor(host, *item, to_find) {
            return Some(found);
        }

        host.stack_pop();
    }

    if host.stack_empty() {
        Some(items)
    } else {
        None
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};
    use std::collections::HashMap;

    struct Item {
        is_game: bool,
        is_folder: bool,
        hidden: bool,
        kid_game: bool,
        name: Vec<u8>,
        source: usize,
        system: usize,
    }

    struct System {
        name: Vec<u8>,
        folder_view_mode: Vec<u8>,
        is_game_system: bool,
        is_collection: bool,
        is_group_child: bool,
        show_hidden: Vec<u8>,
        hidden_extensions: Vec<u8>,
        show_favorites_first: bool,
        index: Option<usize>,
    }

    struct Index {
        filtered: bool,
        relevancy: bool,
        scores: HashMap<usize, i32>,
    }

    struct Mock {
        items: Vec<Item>,
        listed_items: Vec<usize>,
        systems: Vec<System>,
        folders: HashMap<usize, (usize, bool, usize, Option<usize>)>, // system, virtual, child_count, unique game
        index: HashMap<usize, Index>,
        displayed: HashMap<usize, Vec<usize>>,
        hidden_items: Vec<usize>,
        hidden_versions: HashMap<usize, bool>,
        show_hidden: bool,
        force_disable: bool,
        show_folders_first: bool,
        kiosk: bool,
        kid: bool,
        stack: RefCell<Vec<usize>>,
        score_calls: RefCell<Vec<(usize, usize)>>,
        kid_calls: Cell<usize>,
        hidden_ext_calls: Cell<usize>,
        filter_queries: RefCell<Vec<String>>,
    }

    impl Mock {
        fn node(&self, index: usize) -> &Item {
            &self.items[index]
        }

        fn base() -> Self {
            let item = |is_game, is_folder, name: &str, system| Item {
                is_game,
                is_folder,
                hidden: false,
                kid_game: true,
                name: name.as_bytes().to_vec(),
                source: 0,
                system,
            };
            let system = |name: &str| System {
                name: name.as_bytes().to_vec(),
                folder_view_mode: b"having multiple games".to_vec(),
                is_game_system: true,
                is_collection: false,
                is_group_child: false,
                show_hidden: b"".to_vec(),
                hidden_extensions: b"zip".to_vec(),
                show_favorites_first: true,
                index: Some(0),
            };
            Mock {
                items: vec![
                    item(false, true, "root", 0),
                    item(true, false, "A.zip", 0),
                    item(true, false, "B.bin", 0),
                    item(false, true, "Folder", 0),
                    item(true, false, "FolderGame.bin", 0),
                    item(true, false, "HiddenGame.bin", 0),
                    item(false, true, "EmptyFolder", 0),
                    Item {
                        system: 1,
                        source: 7,
                        ..item(false, true, "WinFolder", 1)
                    },
                    item(true, false, "InsideWin.bin", 0),
                ],
                listed_items: vec![1, 2, 3, 5, 6, 7, 8],
                systems: vec![
                    system("nes"),
                    System {
                        is_group_child: true,
                        ..system("windows_installers")
                    },
                ],
                folders: HashMap::from([
                    (0, (0, false, 5, None)),
                    (3, (0, false, 1, Some(4))),
                    (6, (0, false, 0, None)),
                    (7, (1, true, 2, None)),
                ]),
                index: HashMap::from([(
                    0,
                    Index {
                        filtered: true,
                        relevancy: false,
                        scores: HashMap::from([
                            (1, 0),
                            (2, 5),
                            (3, 9),
                            (4, 7),
                            (5, 3),
                            (6, 3),
                            (7, 6),
                            (8, 4),
                        ]),
                    },
                )]),
                displayed: HashMap::from([(0, vec![2, 3, 1, 7]), (3, vec![4, 5]), (7, vec![8])]),
                hidden_items: vec![5],
                hidden_versions: HashMap::new(),
                show_hidden: false,
                force_disable: false,
                show_folders_first: true,
                kiosk: false,
                kid: false,
                stack: RefCell::new(Vec::new()),
                score_calls: RefCell::new(Vec::new()),
                kid_calls: Cell::new(0),
                hidden_ext_calls: Cell::new(0),
                filter_queries: RefCell::new(Vec::new()),
            }
        }
    }

    impl Host for Mock {
        type Node = usize;

        fn system(&self, folder: usize) -> Option<usize> {
            self.items
                .get(folder)
                .map(|item| item.system)
                .filter(|system| *system != usize::MAX)
        }

        fn source(&self, file: usize) -> Option<usize> {
            Some(self.node(file).source)
        }

        fn view_system(&self, system: usize) -> Option<usize> {
            Some(system)
        }

        fn is_game(&self, file: usize) -> bool {
            self.node(file).is_game
        }

        fn is_folder(&self, file: usize) -> bool {
            self.node(file).is_folder
        }

        fn is_virtual_storage(&self, folder: usize) -> bool {
            self.folders
                .get(&folder)
                .is_some_and(|(_, virtual_storage, _, _)| *virtual_storage)
        }

        fn hidden(&self, file: usize) -> bool {
            self.node(file).hidden || self.hidden_items.contains(&file)
        }

        fn kid_game(&self, file: usize) -> bool {
            self.kid_calls.set(self.kid_calls.get() + 1);
            self.node(file).kid_game
        }

        fn child_count(&self, folder: usize) -> usize {
            self.folders
                .get(&folder)
                .map_or(0, |(_, _, count, _)| *count)
        }

        fn file_name(&self, file: usize) -> Vec<u8> {
            self.node(file).name.clone()
        }

        fn unique_game(&self, folder: usize) -> Option<usize> {
            self.folders.get(&folder).and_then(|(_, _, _, game)| *game)
        }

        fn system_name(&self, system: usize) -> Vec<u8> {
            self.systems[system].name.clone()
        }

        fn folder_view_mode(&self, system: usize) -> Vec<u8> {
            self.systems[system].folder_view_mode.clone()
        }

        fn is_game_system(&self, system: usize) -> bool {
            self.systems[system].is_game_system
        }

        fn is_collection(&self, system: usize) -> bool {
            self.systems[system].is_collection
        }

        fn is_group_child(&self, system: usize) -> bool {
            self.systems[system].is_group_child
        }

        fn system_show_hidden(&self, system: usize) -> Vec<u8> {
            self.systems[system].show_hidden.clone()
        }

        fn system_hidden_extensions(&self, system: usize) -> Vec<u8> {
            self.hidden_ext_calls.set(self.hidden_ext_calls.get() + 1);
            self.systems[system].hidden_extensions.clone()
        }

        fn show_favorites_first(&self, system: usize) -> bool {
            self.systems[system].show_favorites_first
        }

        fn show_hidden_files(&self) -> bool {
            self.show_hidden
        }

        fn force_disable_filters(&self) -> bool {
            self.force_disable
        }

        fn show_folders_first(&self) -> bool {
            self.show_folders_first
        }

        fn is_kiosk(&self) -> bool {
            self.kiosk
        }

        fn is_kid(&self) -> bool {
            self.kid
        }

        fn items(&self, _: usize, _: bool, _: Option<usize>) -> Vec<usize> {
            self.filter_queries.borrow_mut().push("items".into());
            self.listed_items.clone()
        }

        fn hidden_versions(&self, items: &[usize], _: bool) -> Vec<bool> {
            items
                .iter()
                .map(|item| self.hidden_versions.get(item).copied().unwrap_or(false))
                .collect()
        }

        fn index(&self, system: usize) -> Option<usize> {
            self.systems[system].index
        }

        fn index_is_filtered(&self, index: usize) -> bool {
            self.index[&index].filtered
        }

        fn index_score(&self, index: usize, file: usize) -> i32 {
            self.score_calls.borrow_mut().push((index, file));
            self.index[&index].scores.get(&file).copied().unwrap_or(0)
        }

        fn index_has_relevancy(&self, index: usize) -> bool {
            self.index[&index].relevancy
        }
    }

    impl CursorHost for Mock {
        type Node = usize;

        fn is_folder(&self, file: usize) -> bool {
            self.node(file).is_folder
        }

        fn displayed_children(&self, folder: usize) -> Vec<usize> {
            self.displayed.get(&folder).cloned().unwrap_or_default()
        }

        fn stack_push(&self, folder: usize) {
            self.stack.borrow_mut().push(folder);
        }

        fn stack_pop(&self) {
            self.stack.borrow_mut().pop();
        }

        fn stack_empty(&self) -> bool {
            self.stack.borrow().is_empty()
        }
    }

    #[test]
    fn filters_scores_and_unique_games() {
        let mock = Mock::base();
        let result = display(&mock, 0);
        // 1 is hidden by its extension, 2 passes, 3 shows its unique game 4, 5 is hidden, 6 is an empty folder,
        // 7 is a windows_installers virtual storage folder kept whole, 8 passes.
        assert_eq!(result.items, [2, 4, 7, 8]);
        // Scores are the ones of the items met before the unique game replaces its folder, with the folders too.
        assert_eq!(result.scores, [(2, 5), (3, 9), (6, 3), (7, 6), (8, 4)]);
        assert_eq!(
            result.rules,
            Rules {
                use_scores: false,
                folders_first: true,
                favorites_first: true
            }
        );
        // kid_game is asked once for each item that reaches the filter, including hidden games, and once for the
        // unique game of the folder. Folders do not ask it.
        assert_eq!(mock.kid_calls.get(), 5);
        // Hidden extensions are only read for game systems that are not collections.
        assert_eq!(mock.hidden_ext_calls.get(), 1);
        assert!(mock.score_calls.borrow().contains(&(0, 4)));
    }

    #[test]
    fn relevancy_and_short_circuits() {
        let mut mock = Mock::base();
        mock.systems[0].folder_view_mode = b"never".to_vec();
        mock.index.get_mut(&0).unwrap().relevancy = true;
        let result = display(&mock, 0);
        assert_eq!(result.items, [2, 3, 6, 7, 8]);
        assert_eq!(result.scores, [(2, 5), (3, 9), (6, 3), (7, 6), (8, 4)]);
        assert_eq!(
            result.rules,
            Rules {
                use_scores: true,
                folders_first: false,
                favorites_first: false
            }
        );

        // A filter index that is not filtered is ignored.
        let mut mock = Mock::base();
        mock.index.get_mut(&0).unwrap().filtered = false;
        let result = display(&mock, 0);
        assert!(result.scores.is_empty());
        assert_eq!(result.items, [2, 4, 7, 8]);

        // A collection does not read the hidden extensions; a system that is not a game system does not either.
        let mut mock = Mock::base();
        mock.systems[0].is_collection = true;
        mock.hidden_ext_calls.set(0);
        let _ = display(&mock, 0);
        assert_eq!(mock.hidden_ext_calls.get(), 0);
        mock.systems[0].is_game_system = false;
        mock.hidden_ext_calls.set(0);
        let _ = display(&mock, 0);
        assert_eq!(mock.hidden_ext_calls.get(), 0);

        // A missing system gives nothing rather than failing.
        let mut mock = Mock::base();
        mock.items[0].system = usize::MAX;
        let result = display(&mock, 0);
        assert!(result.items.is_empty());
        assert!(result.scores.is_empty());
        assert_eq!(result.rules, Rules::default());
    }

    #[test]
    fn cursor_walks_and_keeps_the_stack() {
        let mock = Mock::base();
        assert_eq!(find_at_cursor(&mock, 0, 3), Some(vec![2, 3, 1, 7]));
        assert!(mock.stack.borrow().is_empty());

        let found = find_at_cursor(&mock, 0, 4);
        assert_eq!(found, Some(vec![4, 5]));
        assert_eq!(*mock.stack.borrow(), [3]);

        mock.stack.borrow_mut().clear();
        let found = find_at_cursor(&mock, 0, 8);
        assert_eq!(found, Some(vec![8]));
        assert_eq!(*mock.stack.borrow(), [7]);

        // Nothing found at the root returns the root list; from a nested folder it returns None.
        let mock = Mock::base();
        assert_eq!(find_at_cursor(&mock, 0, 6), Some(vec![2, 3, 1, 7]));
        let mock = Mock::base();
        mock.stack.borrow_mut().push(99);
        assert_eq!(find_at_cursor(&mock, 0, 6), None);
    }
}
