//! The games and the folders of all the systems, with what is in what. A game of a collection is an entry of its own, that
//! gives the one of its system. Folders can also show games that are in another one: these are virtual folders.

use crate::game_fields::Fields;
use crate::library::SystemId;
use std::sync::Arc;

/// An entry. It never becomes the one of another: nothing answers for an entry that was removed.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(C)]
pub struct Id {
    place: u32,
    turn: u32,
}

impl Id {
    /// A number that no other entry has while this one is there
    pub fn number(self) -> usize {
        self.place as usize
    }
}

/// The kinds that a walk wants are added: what a list shows when it is empty is of both.
pub const GAME: u8 = 1;
pub const FOLDER: u8 = 2;

/// What an entry is, that never changes
#[derive(Clone, Default)]
pub struct Entry<T> {
    /// What C++ knows it by
    pub value: T,
    pub kind: u8,
    pub path: Vec<u8>,
    /// The entry of the system, for the one of a collection
    pub source: Option<Id>,
    /// The system that shows it
    pub system: Option<SystemId>,
    /// Nothing for the entry of a collection
    pub fields: Option<Arc<Fields>>,
    /// Its games are in another folder.
    pub is_virtual: bool,
    /// A walk gives this virtual folder in place of what is in it.
    pub is_whole: bool,
}

struct Node<T> {
    entry: Entry<T>,
    is_remote: bool,
    parent: Option<Id>,
    children: Vec<Id>,
}

struct Slot<T> {
    turn: u32,
    node: Option<Node<T>>,
}

pub struct Tree<T> {
    slots: Vec<Slot<T>>,
    free: Vec<u32>,
}

impl<T> Default for Tree<T> {
    fn default() -> Self {
        Self {
            slots: Vec::new(),
            free: Vec::new(),
        }
    }
}

/// What a walk does with an entry that it wants
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Answer {
    Give,
    /// But not without what is in it
    Skip,
    /// With all that is in it
    Hide,
}

/// An entry that a walk meets
struct Step<T> {
    id: Id,
    value: T,
    /// The entry itself is wanted. If not, it is there for what is in it.
    is_wanted: bool,
    /// Without a question
    is_certain: bool,
    /// The step after all that is in it
    next: usize,
}

/// The entries that a walk meets. The questions about them are asked later, when nothing holds the tree any more.
pub struct Walk<T>(Vec<Step<T>>);

impl<T: Copy> Walk<T> {
    pub fn choose(&self, ask: impl FnMut(T) -> Answer) -> Vec<T> {
        self.steps(ask).map(|step| step.value).collect()
    }

    /// All the entries, without a question
    pub fn all(&self) -> Vec<Id> {
        self.steps(|_| Answer::Give).map(|step| step.id).collect()
    }

    fn steps(&self, mut ask: impl FnMut(T) -> Answer) -> impl Iterator<Item = &Step<T>> {
        let mut found = Vec::new();
        let mut place = 0;
        while let Some(step) = self.0.get(place) {
            let answer = match step {
                step if !step.is_wanted => Answer::Skip,
                step if step.is_certain => Answer::Give,
                step => ask(step.value),
            };
            if answer == Answer::Give {
                found.push(step);
            }
            place = if answer == Answer::Hide {
                step.next
            } else {
                place + 1
            };
        }
        found.into_iter()
    }
}

impl<T: Copy> Tree<T> {
    fn node(&self, id: Id) -> Option<&Node<T>> {
        let slot = self.slots.get(id.place as usize)?;
        slot.node.as_ref().filter(|_| slot.turn == id.turn)
    }

    fn node_mut(&mut self, id: Id) -> Option<&mut Node<T>> {
        let slot = self.slots.get_mut(id.place as usize)?;
        slot.node.as_mut().filter(|_| slot.turn == id.turn)
    }

    pub fn add(&mut self, entry: Entry<T>) -> Id {
        let node = Some(Node {
            entry,
            is_remote: false,
            parent: None,
            children: Vec::new(),
        });
        if let Some(place) = self.free.pop() {
            let slot = &mut self.slots[place as usize];
            slot.node = node;
            return Id {
                place,
                turn: slot.turn,
            };
        }
        self.slots.push(Slot { turn: 1, node });
        Id {
            place: (self.slots.len() - 1) as u32,
            turn: 1,
        }
    }

    /// Removes an entry, also from its folder. What is in it stays, without a folder.
    pub fn remove(&mut self, id: Id) {
        self.detach(id);
        for child in self.take_children(id) {
            self.set_parent(child, None);
        }
        let Some(slot) = self.slots.get_mut(id.place as usize) else {
            return;
        };
        if slot.turn == id.turn && slot.node.take().is_some() {
            // a place that was used too many times is left out
            if let Some(turn) = slot.turn.checked_add(1) {
                slot.turn = turn;
                self.free.push(id.place);
            }
        }
    }

    pub fn value(&self, id: Id) -> Option<T> {
        self.node(id).map(|node| node.entry.value)
    }

    pub fn entry(&self, id: Id) -> Option<&Entry<T>> {
        self.node(id).map(|node| &node.entry)
    }

    /// The one of the source, for an entry of a collection
    pub fn path(&self, id: Id) -> &[u8] {
        let node = self.node(id);
        let source = node.and_then(|node| self.node(node.entry.source?));
        source.or(node).map_or(b"", |node| &node.entry.path)
    }

    /// Whether the game is on a server, and not here yet
    pub fn is_remote(&self, id: Id) -> bool {
        let node = self.node(id);
        let source = node.and_then(|node| self.node(node.entry.source?));
        source.or(node).is_some_and(|node| node.is_remote)
    }

    pub fn set_remote(&mut self, id: Id, is_remote: bool) {
        if let Some(node) = self.node_mut(id) {
            node.is_remote = is_remote;
        }
    }

    pub fn parent(&self, id: Id) -> Option<Id> {
        let parent = self.node(id)?.parent?;
        self.node(parent).map(|_| parent)
    }

    fn set_parent(&mut self, id: Id, parent: Option<Id>) {
        if let Some(node) = self.node_mut(id) {
            node.parent = parent;
        }
    }

    /// The entries of a folder that are still there
    pub fn children(&self, id: Id) -> impl Iterator<Item = Id> + '_ {
        let children = self.node(id).map_or(&[][..], |node| &node.children);
        let children = children.iter().copied();
        children.filter(|child| self.node(*child).is_some())
    }

    /// `is_home`: the entry is in this folder. If not, it is only shown there.
    pub fn add_child(&mut self, folder: Id, child: Id, is_home: bool) {
        let Some(node) = self.node_mut(folder) else {
            return;
        };
        node.children.push(child);
        if is_home {
            self.set_parent(child, Some(folder));
        }
    }

    /// Takes an entry out of a folder. The last one takes its place.
    pub fn remove_child(&mut self, folder: Id, child: Id) {
        let Some(node) = self.node_mut(folder) else {
            return;
        };
        if let Some(place) = node.children.iter().position(|item| *item == child) {
            node.children.swap_remove(place);
            self.set_parent(child, None);
        }
    }

    /// Takes an entry out of its folder.
    fn detach(&mut self, id: Id) {
        if let Some(parent) = self.parent(id) {
            self.remove_child(parent, id);
        }
    }

    /// Empties a folder, and gives what was in it. The entries that this folder had are not in one any more.
    pub fn take_children(&mut self, folder: Id) -> Vec<Id> {
        let node = self.node_mut(folder);
        let children = node.map_or(Vec::new(), |node| std::mem::take(&mut node.children));
        for child in &children {
            if self
                .node(*child)
                .is_some_and(|node| node.parent == Some(folder))
            {
                self.set_parent(*child, None);
            }
        }
        children
    }

    /// Takes the virtual folders out of a folder, and gives them. The others keep their order.
    pub fn take_virtual_folders(&mut self, folder: Id) -> Vec<Id> {
        let is_virtual = |id: &Id| self.node(*id).is_some_and(|node| node.entry.is_virtual);
        let (taken, kept) = self.children(folder).partition(is_virtual);
        if let Some(node) = self.node_mut(folder) {
            node.children = kept;
        }
        let taken: Vec<Id> = taken;
        for child in &taken {
            self.set_parent(*child, None);
        }
        taken
    }

    /// Takes a game out of a folder and of those that are in it. A folder that had it is not searched further.
    pub fn remove_shown(&mut self, folder: Id, game: Id) {
        let children: Vec<Id> = self.children(folder).collect();
        for child in children {
            if self.is_folder(child) {
                self.remove_shown(child, game);
            } else if child == game {
                if let Some(node) = self.node_mut(folder) {
                    let place = node.children.iter().position(|item| *item == game);
                    place.map(|place| node.children.remove(place));
                }
                return;
            }
        }
    }

    /// Gives a new order to the entries of a folder. The ones that are not in the list come last.
    pub fn set_order(&mut self, folder: Id, order: &[Id]) {
        let Some(node) = self.node_mut(folder) else {
            return;
        };
        let places: std::collections::HashMap<Id, usize> = order
            .iter()
            .enumerate()
            .map(|(place, id)| (*id, place))
            .collect();
        let place = |id: &Id| places.get(id).copied().unwrap_or(usize::MAX);
        node.children.sort_by_key(place);
    }

    fn is_folder(&self, id: Id) -> bool {
        self.node(id).is_some_and(|node| node.entry.kind == FOLDER)
    }

    /// The entry of a folder, or of those that are in it, that has a path. The last folders are searched first.
    pub fn find(&self, folder: Id, path: &[u8]) -> Option<Id> {
        let mut left: Vec<Id> = self.children(folder).collect();
        while let Some(id) = left.pop() {
            if self.path(id) == path {
                return Some(id);
            }
            if self.is_folder(id) {
                left.extend(self.children(id));
            }
        }
        None
    }

    /// What is in a folder and in those that are in it. `kinds`: the ones to give. `with_virtual`: the virtual folders too.
    pub fn walk(&self, folder: Id, kinds: u8, with_virtual: bool) -> Walk<T> {
        let mut steps = Vec::new();
        self.add_steps(folder, kinds, with_virtual, &mut steps);
        Walk(steps)
    }

    fn add_steps(&self, folder: Id, kinds: u8, with_virtual: bool, steps: &mut Vec<Step<T>>) {
        for (id, node) in self
            .children(folder)
            .filter_map(|id| Some((id, self.node(id)?)))
        {
            let entry = &node.entry;
            let is_wanted = entry.kind & kinds != 0;
            let is_left_out = entry.is_virtual && !with_virtual;
            // the answer about a virtual folder that is left out changes nothing
            if is_left_out || !is_wanted && entry.kind != FOLDER {
                continue;
            }
            let step = |is_wanted, is_certain| Step {
                id,
                value: entry.value,
                is_wanted,
                is_certain,
                next: 0,
            };
            let place = steps.len();
            steps.push(step(is_wanted, false));
            if entry.kind == FOLDER && self.children(id).next().is_some() {
                if entry.is_virtual && entry.is_whole {
                    steps.push(step(true, true));
                    steps[place + 1].next = place + 2;
                } else {
                    self.add_steps(id, kinds, with_virtual, steps);
                }
            }
            steps[place].next = steps.len();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn entry(value: usize, kind: u8, path: &str) -> Entry<usize> {
        Entry {
            value,
            kind,
            path: path.into(),
            ..Entry::default()
        }
    }

    /// 1: a folder with 2, a game, and 3, a folder with 4, a game
    fn small() -> (Tree<usize>, [Id; 4]) {
        let mut tree = Tree::default();
        let root = tree.add(entry(1, FOLDER, "/r"));
        let game = tree.add(entry(2, GAME, "/r/a"));
        let folder = tree.add(entry(3, FOLDER, "/r/f"));
        let inside = tree.add(entry(4, GAME, "/r/f/b"));
        tree.add_child(root, game, true);
        tree.add_child(root, folder, true);
        tree.add_child(folder, inside, true);
        (tree, [root, game, folder, inside])
    }

    fn values(tree: &Tree<usize>, folder: Id) -> Vec<usize> {
        tree.children(folder)
            .filter_map(|id| tree.value(id))
            .collect()
    }

    #[test]
    fn a_removed_entry_never_comes_back() {
        let (mut tree, [root, game, folder, inside]) = small();
        let shown = tree.add(Entry {
            is_virtual: true,
            ..entry(5, FOLDER, "")
        });
        tree.add_child(shown, game, false);
        assert_eq!(tree.parent(game), Some(root));

        tree.remove(game);
        let new = tree.add(entry(6, GAME, "/r/c"));
        assert_eq!(new.place, game.place);
        assert_eq!((tree.value(game), tree.path(game)), (None, &b""[..]));
        assert!(values(&tree, shown).is_empty());
        assert_eq!(values(&tree, root), [3]);

        tree.remove(folder);
        assert_eq!(tree.parent(inside), None);
        assert!(values(&tree, root).is_empty());
        tree.remove(folder);
        tree.add_child(folder, new, true);
        assert_eq!(tree.parent(new), None);
    }

    #[test]
    fn collections_follow_the_game() {
        let (mut tree, [root, game, ..]) = small();
        let copy = tree.add(Entry {
            source: Some(game),
            ..entry(7, GAME, "")
        });
        tree.set_remote(game, true);
        assert!(tree.is_remote(copy));
        assert_eq!(tree.path(copy), b"/r/a");
        assert_eq!(
            tree.find(root, b"/r/f/b").and_then(|id| tree.value(id)),
            Some(4)
        );
        assert_eq!(tree.find(root, b"/r"), None);
    }

    #[test]
    fn walks() {
        let (mut tree, [root, game, folder, _]) = small();
        let all = |_: usize| Answer::Give;
        assert_eq!(tree.walk(root, GAME, true).choose(all), [2, 4]);
        assert_eq!(tree.walk(root, GAME | FOLDER, true).choose(all), [2, 3, 4]);
        let answer = |wanted| move |value| if value == 3 { wanted } else { Answer::Give };
        let walk = tree.walk(root, GAME | FOLDER, true);
        assert_eq!(walk.choose(answer(Answer::Skip)), [2, 4]);
        assert_eq!(walk.choose(answer(Answer::Hide)), [2]);

        for (value, is_whole) in [(5, false), (6, true)] {
            let shown = tree.add(Entry {
                is_virtual: true,
                is_whole,
                ..entry(value, FOLDER, "")
            });
            tree.add_child(shown, game, false);
            tree.add_child(root, shown, true);
        }
        assert_eq!(tree.walk(root, GAME, true).choose(all), [2, 4, 2, 6]);
        assert_eq!(tree.walk(root, GAME, false).choose(all), [2, 4]);

        // a whole folder without a game is not given
        let shown = tree.children(root).last().unwrap();
        tree.remove_shown(shown, game);
        assert_eq!(tree.walk(root, GAME, true).choose(all), [2, 4, 2]);
        tree.remove_shown(folder, game);
        assert_eq!(tree.take_virtual_folders(root).len(), 2);
        assert_eq!(values(&tree, root), [2, 3]);
        tree.set_order(root, &[folder, game]);
        assert_eq!(values(&tree, root), [3, 2]);
        assert_eq!(tree.take_children(root), [folder, game]);
        assert_eq!(tree.parent(game), None);
    }
}
