//! The options of a menu: their names, their flags, the order and which ones are chosen.
//!
//! C++ keeps what each option is (its type `T`) and builds the components. Comparisons of those
//! objects are given as callbacks by index, and the text of a number of selected options comes from
//! the translation of C++.

use crate::{case, text};

/// Logged by `getSelectedId` when no entry is selected.
pub const NO_SELECTION_MESSAGE: &[u8] =
    b"OptionListComponent::getSelectedId() - no selected element found, defaulting to 0";

/// One option of the list. `object` stays in C++, at the same index.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Entry {
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    pub selected: bool,
    pub tree_child: bool,
    pub group: Vec<u8>,
}

/// What `remove` did.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Removal {
    /// The index that was removed, or None when no entry had that name.
    pub index: Option<usize>,
    /// The removed entry was selected, so the first entry was selected instead.
    pub selected_first: bool,
}

/// What a move to the left or to the right did.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Move {
    /// False when the list was empty: nothing changed and nothing was notified.
    pub moved: bool,
    /// `getSelectedId` found no selected entry and used 0.
    pub warned: bool,
}

/// What `onSelectedChanged` shows in the component, before the C++ updates the widgets.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Shown {
    /// A single selection without a selected entry: the text is left as it was.
    Nothing,
    /// The name of the selected entry in capitals, with the left and right arrows.
    Single(Vec<u8>),
    /// The trimmed names of the selected entries, separated by `, `, with the left and right arrows.
    Names(Vec<u8>),
    /// How many entries are selected: C++ localizes this count with `ngettext`.
    Count(usize),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Help {
    /// Left and right change the selection.
    pub change: bool,
    /// OK opens the list or selects.
    pub select: bool,
}

/// What `getSelectedId` returns: the index of the first selected entry, or 0 with a warning.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SelectedId {
    pub index: usize,
    pub warned: bool,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct OptionList {
    entries: Vec<Entry>,
    /// The group that the next added entry will have.
    group: Vec<u8>,
    multi_select: bool,
    multi_select_show_names: bool,
    popup_open: bool,
    pending_fill: bool,
}

impl OptionList {
    pub fn new(multi_select: bool, multi_select_show_names: bool) -> Self {
        Self {
            entries: Vec::new(),
            group: Vec::new(),
            multi_select,
            multi_select_show_names,
            popup_open: false,
            pending_fill: false,
        }
    }

    pub fn is_multi_select(&self) -> bool {
        self.multi_select
    }

    pub fn entries(&self) -> &[Entry] {
        &self.entries
    }

    pub fn entry(&self, index: i32) -> Option<&Entry> {
        usize::try_from(index)
            .ok()
            .and_then(|i| self.entries.get(i))
    }

    pub fn size(&self) -> usize {
        self.entries.len()
    }

    /// Adds an entry unless `distinct` and an entry already has that name. Returns the new index.
    pub fn add_ex(
        &mut self,
        name: &[u8],
        description: &[u8],
        selected: bool,
        tree_child: bool,
        distinct: bool,
    ) -> Option<usize> {
        if distinct && self.entries.iter().any(|entry| entry.name == name) {
            return None;
        }
        let group = std::mem::take(&mut self.group);
        let index = self.entries.len();
        self.entries.push(Entry {
            name: name.to_vec(),
            description: description.to_vec(),
            selected,
            tree_child,
            group,
        });
        Some(index)
    }

    pub fn add(
        &mut self,
        name: &[u8],
        selected: bool,
        distinct: bool,
        tree_child: bool,
    ) -> Option<usize> {
        self.add_ex(name, b"", selected, tree_child, distinct)
    }

    /// Sets the group of the next entry that is added.
    pub fn add_group(&mut self, name: &[u8]) {
        self.group = name.to_vec();
    }

    /// Removes the first entry with that name. If it was selected, selects the first entry.
    pub fn remove(&mut self, name: &[u8]) -> Removal {
        let Some(index) = self.entries.iter().position(|entry| entry.name == name) else {
            return Removal {
                index: None,
                selected_first: false,
            };
        };
        let was_selected = self.entries[index].selected;
        self.entries.remove(index);
        if was_selected {
            self.select_first_item();
        }
        Removal {
            index: Some(index),
            selected_first: was_selected,
        }
    }

    pub fn clear(&mut self) {
        self.entries.clear();
    }

    pub fn select_first_item(&mut self) {
        for entry in &mut self.entries {
            entry.selected = false;
        }
        if let Some(entry) = self.entries.first_mut() {
            entry.selected = true;
        }
    }

    /// The end of `addRange`: selects the first entry when none is selected. True when it did.
    pub fn finish_range(&mut self) -> bool {
        if self.has_selection() {
            return false;
        }
        self.select_first_item();
        true
    }

    pub fn select_all(&mut self) {
        for entry in &mut self.entries {
            entry.selected = true;
        }
    }

    pub fn select_none(&mut self) {
        for entry in &mut self.entries {
            entry.selected = false;
        }
    }

    pub fn has_selection(&self) -> bool {
        self.entries.iter().any(|entry| entry.selected)
    }

    pub fn selected_name(&self) -> &[u8] {
        self.entries
            .iter()
            .find(|entry| entry.selected)
            .map_or(&[][..], |entry| entry.name.as_slice())
    }

    pub fn selected_index(&self) -> Option<usize> {
        self.entries.iter().position(|entry| entry.selected)
    }

    /// The index of the first selected entry, or 0 and `warned` when there is none.
    pub fn selected_id(&self) -> SelectedId {
        match self.selected_index() {
            Some(index) => SelectedId {
                index,
                warned: false,
            },
            None => SelectedId {
                index: 0,
                warned: true,
            },
        }
    }

    /// Whether the selected object differs from the one remembered first. `same_as_first(index)`
    /// compares the object at `index` with that remembered object. False unless exactly one is selected.
    pub fn changed(&self, same_as_first: impl Fn(usize) -> bool) -> bool {
        let mut selected = self
            .entries
            .iter()
            .enumerate()
            .filter(|(_, entry)| entry.selected);
        let Some((index, _)) = selected.next() else {
            return false;
        };
        if selected.next().is_some() {
            return false;
        }
        !same_as_first(index)
    }

    /// The name of the first entry whose object matches, or None.
    pub fn item_display_name(&self, same: impl Fn(usize) -> bool) -> Option<&[u8]> {
        for (index, entry) in self.entries.iter().enumerate() {
            if same(index) {
                return Some(&entry.name);
            }
        }
        None
    }

    /// Toggles the selected flag of one entry. Returns its new state, or None for a wrong index.
    pub fn toggle(&mut self, index: usize) -> Option<bool> {
        let entry = self.entries.get_mut(index)?;
        entry.selected = !entry.selected;
        Some(entry.selected)
    }

    /// Chooses one entry as the popup does: the first selected is cleared (or 0 with a warning when
    /// none was selected) and `index` becomes selected. Returns whether a warning was needed.
    pub fn choose(&mut self, index: usize) -> Option<bool> {
        if index >= self.entries.len() {
            return None;
        }
        let SelectedId { index: old, warned } = self.selected_id();
        self.entries[old].selected = false;
        self.entries[index].selected = true;
        Some(warned)
    }

    /// Moves the selection to the left or to the right, around the ends. Does nothing on an empty list.
    pub fn move_selection(&mut self, right: bool) -> Move {
        if self.entries.is_empty() {
            return Move {
                moved: false,
                warned: false,
            };
        }
        let SelectedId {
            index: current,
            warned,
        } = self.selected_id();
        let next = if right {
            (current + 1) % self.entries.len()
        } else if current == 0 {
            self.entries.len() - 1
        } else {
            current - 1
        };
        self.entries[current].selected = false;
        self.entries[next].selected = true;
        Move {
            moved: true,
            warned,
        }
    }

    /// The end of a refill: when the selected object changed, selects the entry whose object matches it.
    /// When nothing is selected afterwards, selects the first entry. True when it selected the first.
    pub fn refill_finish(
        &mut self,
        current_differs_from_initial: bool,
        same_current: impl Fn(usize) -> bool,
    ) -> bool {
        if current_differs_from_initial {
            if let Some(index) = (0..self.entries.len()).find(|&i| same_current(i)) {
                for (i, entry) in self.entries.iter_mut().enumerate() {
                    entry.selected = i == index;
                }
            }
        }
        if self.has_selection() {
            return false;
        }
        self.select_first_item();
        true
    }

    /// What the component shows for the current selection, as the old `onSelectedChanged` did.
    pub fn shown(&self) -> Shown {
        if self.multi_select && self.multi_select_show_names {
            let mut name = Vec::new();
            for entry in self.entries.iter().filter(|entry| entry.selected) {
                let part = text::trim(&entry.name);
                if name.is_empty() {
                    name.extend_from_slice(part);
                } else {
                    name.extend_from_slice(b", ");
                    name.extend_from_slice(part);
                }
            }
            return Shown::Names(name);
        }
        if self.multi_select {
            return Shown::Count(self.entries.iter().filter(|entry| entry.selected).count());
        }
        let Some(entry) = self.entries.iter().find(|entry| entry.selected) else {
            return Shown::Nothing;
        };
        let mut name = entry.name.clone();
        let length = case::make_upper(&mut name);
        name.truncate(length);
        Shown::Single(name)
    }

    pub fn help(&self) -> Help {
        Help {
            change: !self.multi_select,
            select: true,
        }
    }

    /// Opens the popup: a fill that arrives while it is open waits for it to close.
    pub fn popup_opened(&mut self) {
        self.popup_open = true;
    }

    /// Closes the popup. True when a fill is waiting and `onPopupClosed` has to post it to the UI thread.
    pub fn popup_closed(&mut self) -> bool {
        self.popup_open = false;
        self.pending_fill
    }

    /// A fill arrived on the UI thread. True when the popup is closed and it can run at once.
    pub fn request_fill(&mut self) -> bool {
        self.pending_fill = true;
        !self.popup_open
    }

    /// Whether a posted fill may run now: one waits and the popup is closed again.
    pub fn can_apply_fill(&self) -> bool {
        self.pending_fill && !self.popup_open
    }

    /// Takes the waiting fill, clearing the mark. True when one was waiting.
    pub fn take_fill(&mut self) -> bool {
        std::mem::replace(&mut self.pending_fill, false)
    }

    pub fn popup_open(&self) -> bool {
        self.popup_open
    }

    pub fn has_pending_fill(&self) -> bool {
        self.pending_fill
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn names(list: &OptionList) -> Vec<Vec<u8>> {
        list.entries()
            .iter()
            .map(|entry| entry.name.clone())
            .collect()
    }

    fn selected(list: &OptionList) -> Vec<usize> {
        list.entries()
            .iter()
            .enumerate()
            .filter(|(_, entry)| entry.selected)
            .map(|(index, _)| index)
            .collect()
    }

    fn three(multi: bool, show_names: bool) -> OptionList {
        let mut list = OptionList::new(multi, show_names);
        list.add_ex(b"one", b"first", true, false, true);
        list.add_ex(b" two ", b"second", false, true, true);
        list.add_ex(b"three", b"", false, false, true);
        list
    }

    #[test]
    fn adds_entries_and_keeps_the_group_for_the_next_one() {
        let mut list = OptionList::new(false, false);
        assert_eq!(list.add_ex(b"one", b"desc", true, false, true), Some(0));
        list.add_group(b"group");
        assert_eq!(list.add(b"one", false, false, true), Some(1));
        assert_eq!(list.add_ex(b"two", b"", false, true, true), Some(2));
        assert_eq!(list.add_ex(b"two", b"again", false, false, true), None);
        assert_eq!(list.size(), 3);
        assert_eq!(
            names(&list),
            vec![b"one".to_vec(), b"one".to_vec(), b"two".to_vec()]
        );
        assert_eq!(list.entry(0).unwrap().group, b"");
        assert_eq!(list.entry(1).unwrap().group, b"group");
        assert_eq!(list.entry(2).unwrap().group, b"");
        assert_eq!(list.entry(2).unwrap().description, b"");
        assert!(list.entry(2).unwrap().tree_child);
        assert_eq!(list.entry(-1), None);
        assert_eq!(list.entry(3), None);

        // An ignored duplicate does not consume the pending group
        list.add_group(b"kept");
        assert_eq!(list.add_ex(b"one", b"", false, false, true), None);
        assert_eq!(list.add(b"three", false, true, false), Some(3));
        assert_eq!(list.entry(3).unwrap().group, b"kept");
    }

    #[test]
    fn selection_queries_and_changes() {
        let mut list = three(false, false);
        assert_eq!(list.selected_index(), Some(0));
        assert_eq!(list.selected_name(), b"one");
        assert_eq!(
            list.selected_id(),
            SelectedId {
                index: 0,
                warned: false
            }
        );
        assert!(list.has_selection());

        list.select_none();
        assert!(!list.has_selection());
        assert_eq!(list.selected_index(), None);
        assert_eq!(list.selected_name(), b"");
        assert_eq!(
            list.selected_id(),
            SelectedId {
                index: 0,
                warned: true
            }
        );

        assert!(list.finish_range());
        assert_eq!(selected(&list), vec![0]);
        assert!(!list.finish_range());
        assert_eq!(selected(&list), vec![0]);

        list.select_all();
        assert_eq!(selected(&list), vec![0, 1, 2]);
        list.select_first_item();
        assert_eq!(selected(&list), vec![0]);

        let mut empty = OptionList::new(false, false);
        assert!(!empty.has_selection());
        assert_eq!(empty.selected_name(), b"");
        assert_eq!(empty.selected_index(), None);
        assert!(empty.finish_range());
        assert_eq!(empty.selected_index(), None);
    }

    #[test]
    fn remove_clears_or_selects_the_first() {
        let mut list = three(false, false);
        let removal = list.remove(b"three");
        assert_eq!(
            removal,
            Removal {
                index: Some(2),
                selected_first: false
            }
        );
        assert_eq!(selected(&list), vec![0]);
        assert_eq!(list.remove(b"none").index, None);

        let removal = list.remove(b"one");
        assert_eq!(
            removal,
            Removal {
                index: Some(0),
                selected_first: true
            }
        );
        assert_eq!(selected(&list), vec![0]);
        assert_eq!(list.selected_name(), b" two ");

        let removal = list.remove(b" two ");
        assert_eq!(removal.index, Some(0));
        assert!(removal.selected_first);
        assert!(!list.has_selection());
        assert_eq!(list.size(), 0);
    }

    #[test]
    fn clear_leaves_the_pending_group() {
        let mut list = three(false, false);
        list.add_group(b"group");
        list.clear();
        assert_eq!(list.size(), 0);
        assert!(!list.has_selection());
        list.add(b"new", true, true, false);
        assert_eq!(list.entry(0).unwrap().group, b"group");
        assert_eq!(selected(&list), vec![0]);
    }

    #[test]
    fn moves_around_the_ends_and_warns_without_selection() {
        let mut list = three(false, false);
        let moved = list.move_selection(false);
        assert_eq!(
            moved,
            Move {
                moved: true,
                warned: false
            }
        );
        assert_eq!(selected(&list), vec![2]);
        list.move_selection(true);
        assert_eq!(selected(&list), vec![0]);
        list.move_selection(true);
        assert_eq!(selected(&list), vec![1]);

        list.select_none();
        let moved = list.move_selection(false);
        assert_eq!(
            moved,
            Move {
                moved: true,
                warned: true
            }
        );
        assert_eq!(selected(&list), vec![2]);

        let mut one = OptionList::new(false, false);
        one.add(b"only", false, true, false);
        let moved = one.move_selection(true);
        assert!(moved.moved && moved.warned);
        assert_eq!(selected(&one), vec![0]);

        let mut empty = OptionList::new(false, false);
        assert_eq!(
            empty.move_selection(false),
            Move {
                moved: false,
                warned: false
            }
        );
    }

    #[test]
    fn popup_toggle_choose_and_select_all() {
        let mut list = three(true, false);
        assert_eq!(list.toggle(1), Some(true));
        assert_eq!(selected(&list), vec![0, 1]);
        assert_eq!(list.toggle(5), None);
        list.select_none();
        assert!(list.choose(2).unwrap());
        assert_eq!(selected(&list), vec![2]);
        assert!(!list.choose(1).unwrap());
        assert_eq!(selected(&list), vec![1]);
        assert_eq!(list.choose(3), None);

        list.select_all();
        assert_eq!(selected(&list), vec![0, 1, 2]);
        list.select_none();
        assert!(selected(&list).is_empty());
    }

    #[test]
    fn changed_compares_the_only_selected_object() {
        let mut list = three(false, false);
        // The callback says whether the selected object is the first remembered one
        assert!(!list.changed(|index| index == 0));
        assert!(list.changed(|index| index != 0));
        list.select_none();
        assert!(!list.changed(|_| false));
        list.select_all();
        assert!(!list.changed(|_| false));
        list.select_first_item();
        assert!(!list.changed(|index| index == 0));
        assert!(list.changed(|_| false));
    }

    #[test]
    fn item_display_name_uses_the_callback() {
        let mut list = OptionList::new(false, false);
        list.add_ex(b"name", b"", false, false, true);
        list.add_ex(b"other", b"", false, false, true);
        assert_eq!(
            list.item_display_name(|index| index == 1),
            Some(&b"other"[..])
        );
        assert_eq!(list.item_display_name(|index| index == 2), None);
        assert_eq!(
            list.item_display_name(|index| index < 2 && index == 0),
            Some(&b"name"[..])
        );
    }

    #[test]
    fn shown_texts() {
        let mut simple = three(false, false);
        assert_eq!(simple.shown(), Shown::Single(b"ONE".to_vec()));
        simple.select_none();
        assert_eq!(simple.shown(), Shown::Nothing);

        let mut accented = OptionList::new(false, false);
        accented.add(b"caf\xc3\xa9", true, true, false);
        assert_eq!(accented.shown(), Shown::Single(b"CAF\xc3\x89".to_vec()));

        let mut multi = three(true, false);
        assert_eq!(multi.shown(), Shown::Count(1));
        multi.select_all();
        assert_eq!(multi.shown(), Shown::Count(3));
        multi.select_none();
        assert_eq!(multi.shown(), Shown::Count(0));

        let mut names = three(true, true);
        names.select_all();
        assert_eq!(names.shown(), Shown::Names(b"one, two, three".to_vec()));
        names.select_none();
        assert_eq!(names.shown(), Shown::Names(Vec::new()));
        names.select_first_item();
        assert_eq!(names.shown(), Shown::Names(b"one".to_vec()));

        // A first selected name that is empty is skipped, a later empty one is added
        let mut empty_names = OptionList::new(true, true);
        empty_names.add(b"  ", true, true, false);
        empty_names.add(b" two ", true, true, false);
        empty_names.add(b"\t", true, true, false);
        assert_eq!(empty_names.shown(), Shown::Names(b"two, ".to_vec()));
    }

    #[test]
    fn refill_keeps_the_current_object_when_it_changed() {
        let mut list = OptionList::new(false, false);
        list.add_ex(b"old", b"", true, false, true);
        list.clear();
        list.add_ex(b"a", b"", false, false, true);
        list.add_ex(b"b", b"", true, false, true);
        // current differs from initial and is found at index 0
        let selected_first = list.refill_finish(true, |index| index == 0);
        assert!(!selected_first);
        assert_eq!(selected(&list), vec![0]);

        // no match leaves the selection that the fill made
        let selected_first = list.refill_finish(true, |_| false);
        assert!(!selected_first);
        assert_eq!(selected(&list), vec![0]);

        // current is the initial one: keep what fill selected
        list.select_none();
        let selected_first = list.refill_finish(false, |_| true);
        assert!(selected_first);
        assert_eq!(selected(&list), vec![0]);

        // a match whose entry was not selected yet replaces the fill selection
        list.select_all();
        list.refill_finish(true, |index| index == 1);
        assert_eq!(selected(&list), vec![1]);

        let mut empty = OptionList::new(false, false);
        assert!(empty.refill_finish(true, |_| false));
        assert_eq!(selected(&empty), Vec::<usize>::new());
    }

    #[test]
    fn help_prompts() {
        let simple = OptionList::new(false, false);
        assert_eq!(
            simple.help(),
            Help {
                change: true,
                select: true
            }
        );
        let multi = OptionList::new(true, true);
        assert_eq!(
            multi.help(),
            Help {
                change: false,
                select: true
            }
        );
    }

    #[test]
    fn a_fill_waits_while_the_popup_is_open() {
        let mut list = OptionList::new(false, false);
        assert!(!list.popup_open());
        assert!(!list.has_pending_fill());
        assert!(!list.can_apply_fill());
        assert!(!list.popup_closed());

        list.popup_opened();
        assert!(list.popup_open());
        assert!(!list.request_fill());
        assert!(list.has_pending_fill());
        assert!(!list.can_apply_fill());
        assert!(list.popup_closed());
        assert!(!list.popup_open());
        assert!(list.has_pending_fill());
        assert!(list.can_apply_fill());
        assert!(list.take_fill());
        assert!(!list.has_pending_fill());
        assert!(!list.can_apply_fill());
        assert!(!list.take_fill());

        // A fill while the popup is closed runs at once
        assert!(list.request_fill());
        assert!(list.has_pending_fill());
        assert!(list.can_apply_fill());
        assert!(list.take_fill());

        // Reopening before the posted fill runs keeps it waiting
        list.popup_opened();
        assert!(!list.request_fill());
        assert!(list.popup_closed());
        list.popup_opened();
        assert!(!list.can_apply_fill());
        assert!(list.has_pending_fill());
        assert!(list.popup_closed());
        assert!(list.can_apply_fill());
        assert!(list.take_fill());
        assert!(!list.popup_closed());
    }
}
